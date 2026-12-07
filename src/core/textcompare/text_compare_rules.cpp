// SPDX-License-Identifier: AGPL-3.0-only
//
// Chrono Compare, a program that compares and merges files and folders.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
//
// This program is free software: you can redistribute it and/or modify it
// under the terms of the GNU Affero General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero
// General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.

#include "textcompare/text_compare_rules.h"

#include "formats/format_line_weight.h"

#include <QMap>

// --- Version ------------------------------------------------------------
// text_compare_rules.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Each text of a merge by its own format
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

// The number of text the session itself calls unimportant.
constexpr int unimportantElement = 0;
constexpr int linesPerCheck = 512;

void attachRanges(AnalyzedText& analyzed, std::vector<QList<ElementRange>> ranges, std::vector<GrammarState> states)
{
    auto shared = std::make_shared<const std::vector<QList<ElementRange>>>(std::move(ranges));
    analyzed.states = std::make_shared<const std::vector<GrammarState>>(std::move(states));
    analyzed.ranges = shared;
    analyzed.text.elements = [shared](int line) {
        return line < int(shared->size()) ? (*shared)[size_t(line)] : QList<ElementRange>();
    };
}

bool isStopped(const CompareControl& control)
{
    return control.isCancelled && control.isCancelled();
}

} // namespace

TextCompareRules::TextCompareRules(const TextSessionSettings& settings, const FileFormat& left,
                                   const FileFormat& right)
    : TextCompareRules(settings, {left, right})
{
}

TextCompareRules::TextCompareRules(const TextSessionSettings& settings, const QList<FileFormat>& formats)
    : m_sides(size_t(formats.size()))
{
    m_settings.alignment = settings.alignment;
    m_settings.replacements = settings.replacements;
    ImportanceSettings& importance = m_settings.importance;
    importance.leadingWhitespace = settings.leadingWhitespace;
    importance.embeddedWhitespace = settings.embeddedWhitespace;
    importance.trailingWhitespace = settings.trailingWhitespace;
    importance.everythingElse = settings.everythingElse;
    importance.characterCase = settings.characterCase;
    importance.orphanLinesAlwaysImportant = settings.orphanLinesAlwaysImportant;
    importance.compareLineEndings = settings.compareLineEndings;
    importance.elements.insert(unimportantElement, {false, true});
    for (const FileFormat& format : formats) {
        importance.columnBasedData = importance.columnBasedData || format.text.columnBasedData;
        m_linesAreIndependent = m_linesAreIndependent || format.text.linesAreIndependent;
    }

    // An element has the same number on every side, whatever its place in the grammars.
    QMap<QString, int> numbers;
    for (size_t i = 0; i < m_sides.size(); ++i) {
        Side& side = m_sides[i];
        const FileFormat& format = formats.at(qsizetype(i));
        const Grammar& grammar = format.text.grammar;
        side.classifier = std::make_shared<const GrammarClassifier>(grammar);
        side.weigher = FormatLineWeigher(format.text.lineWeights);
        for (const QString& name : side.classifier->elementNames()) {
            auto known = numbers.find(name);
            if (known == numbers.end()) {
                known = numbers.insert(name, int(numbers.size()) + 1);
                const auto item = std::ranges::find(grammar, name, &GrammarItem::element);
                importance.elements.insert(*known, {!settings.unimportantElements.contains(name),
                                                    item == grammar.end() || item->caseSensitive});
            }
            side.numbers.push_back(*known);
        }
    }
    for (const UnimportantText& text : settings.unimportantTexts) {
        m_unimportant.emplace_back(QStringList{text.text}, text.regularExpression, text.matchCase,
                                   GrammarTextFinder::Words::Anywhere);
    }
}

QList<ElementRange> TextCompareRules::rangesOf(const QString& line, const Side& side, GrammarState& state,
                                               bool isFirstLine) const
{
    QList<ElementRange> ranges;
    if (!side.classifier->isEmpty()) {
        const ClassifiedLine classified = side.classifier->classify(line, state, isFirstLine);
        state = classified.next;
        for (const GrammarRun& run : classified.runs) {
            if (run.element >= 0 && run.element < int(side.numbers.size())) {
                ranges.append({int(run.start), int(run.length), side.numbers[size_t(run.element)]});
            }
        }
    }
    if (!m_unimportant.empty()) {
        coverUnimportant(line, ranges);
    }
    return ranges;
}

// Text that is unimportant in the session is that first, whatever the grammar says.
void TextCompareRules::coverUnimportant(const QString& line, QList<ElementRange>& ranges) const
{
    const QString readable = readableByGrammar(line);
    std::vector<int> elements; // per character; -1: none
    for (const GrammarTextFinder& finder : m_unimportant) {
        for (GrammarFoundText found = finder.find(readable, 0); found.found();
             found = finder.find(readable, found.end())) {
            if (elements.empty()) {
                elements.assign(size_t(line.size()), -1);
                for (const ElementRange& range : std::as_const(ranges)) {
                    std::fill_n(elements.begin() + range.start, range.length, range.element);
                }
            }
            std::fill_n(elements.begin() + found.start, found.length, unimportantElement);
        }
    }
    if (elements.empty()) {
        return;
    }
    ranges.clear();
    for (int start = 0; start < int(elements.size());) {
        int end = start + 1;
        while (end < int(elements.size()) && elements[size_t(end)] == elements[size_t(start)]) {
            ++end;
        }
        if (elements[size_t(start)] >= 0) {
            ranges.append({start, end - start, elements[size_t(start)]});
        }
        start = end;
    }
}

std::optional<AnalyzedText> TextCompareRules::analyze(ComparedText text, CompareSide compareSide,
                                                      const CompareControl& control) const
{
    return analyze(std::move(text), compareSide == CompareSide::Left ? 0 : 1, control);
}

std::optional<AnalyzedText> TextCompareRules::analyze(ComparedText text, int number,
                                                      const CompareControl& control) const
{
    const Side& side = m_sides[size_t(number)];
    AnalyzedText analyzed{std::move(text), {}, {}};
    const int count = analyzed.text.count();
    if (!side.weigher.isEmpty()) {
        analyzed.text.weights.reserve(count);
        for (const QString& line : std::as_const(analyzed.text.lines)) {
            analyzed.text.weights.append(side.weigher.weightOf(line));
        }
    }
    if (!hasElements(side)) {
        return analyzed;
    }
    std::vector<QList<ElementRange>> ranges;
    std::vector<GrammarState> states;
    ranges.reserve(size_t(count));
    states.reserve(size_t(count) + 1);
    GrammarState state;
    for (int line = 0; line < count; ++line) {
        if (line % linesPerCheck == 0 && isStopped(control)) {
            return std::nullopt;
        }
        states.push_back(state);
        ranges.push_back(rangesOf(analyzed.text.lines.at(line), side, state, line == 0));
    }
    states.push_back(state);
    attachRanges(analyzed, std::move(ranges), std::move(states));
    return analyzed;
}

std::optional<AnalyzedEdit> TextCompareRules::analyzeEdit(const AnalyzedText& before, ComparedText text,
                                                          const LineEdit& edit, const CompareControl& control) const
{
    const Side& side = sideOf(edit.side);
    const int moved = edit.insertedCount - edit.removedCount;
    if (before.text.count() + moved != text.count() || edit.firstLine + edit.removedCount > before.text.count()) {
        // It does not fit; the comparison sees that too and starts again.
        std::optional<AnalyzedText> whole = analyze(std::move(text), edit.side, control);
        return whole ? std::optional<AnalyzedEdit>({std::move(*whole), edit}) : std::nullopt;
    }
    AnalyzedEdit result{{std::move(text), {}, {}}, edit};
    ComparedText& now = result.text.text;
    if (!side.weigher.isEmpty()) {
        now.weights = before.text.weights.first(edit.firstLine);
        for (int line = 0; line < edit.insertedCount; ++line) {
            now.weights.append(side.weigher.weightOf(now.lines.at(edit.firstLine + line)));
        }
        now.weights.append(before.text.weights.sliced(edit.firstLine + edit.removedCount));
    }
    if (!hasElements(side)) {
        return result;
    }
    const auto first = std::ptrdiff_t(edit.firstLine);
    std::vector<QList<ElementRange>> ranges(before.ranges->begin(), before.ranges->begin() + first);
    std::vector<GrammarState> states(before.states->begin(), before.states->begin() + first);
    GrammarState state = (*before.states)[size_t(first)];
    int line = edit.firstLine;
    // Behind the edit only as far as the grammar sees the lines differently.
    for (; line < now.count(); ++line) {
        if (line >= edit.firstLine + edit.insertedCount && (*before.states)[size_t(line - moved)] == state
            && line > 0 && line - moved > 0) {
            break;
        }
        if (line % linesPerCheck == 0 && isStopped(control)) {
            return std::nullopt;
        }
        states.push_back(state);
        ranges.push_back(rangesOf(now.lines.at(line), side, state, line == 0));
    }
    result.edit.insertedCount = std::max(edit.insertedCount, line - edit.firstLine);
    result.edit.removedCount = result.edit.insertedCount - moved;
    ranges.insert(ranges.end(), before.ranges->begin() + (line - moved), before.ranges->end());
    states.insert(states.end(), before.states->begin() + (line - moved), before.states->end());
    states[size_t(line)] = state;
    attachRanges(result.text, std::move(ranges), std::move(states));
    return result;
}

LineEdit combinedEdit(const LineEdit& first, const LineEdit& second)
{
    const int start = std::min(first.firstLine, second.firstLine);
    // Where the first and the second edit end, in the lines between the two.
    const int end = std::max(first.firstLine + first.insertedCount, second.firstLine + second.removedCount);
    return {first.side, start, end - first.insertedCount + first.removedCount - start,
            end - second.removedCount + second.insertedCount - start};
}

} // namespace chrono_compare
