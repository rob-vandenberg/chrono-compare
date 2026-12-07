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

#include "text_comparison.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// text_comparison.cpp 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: A type named apart from the one of the grammars
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

// The rows compared again around an edit reach at least this far, and end
// where this many rows in a row match.
constexpr int rowsAroundEdit = 30;
constexpr int matchingRowsToStop = 4;

// Where a line of the edited side went; -1 when the edit removed it.
int movedLine(int line, const LineEdit &edit)
{
    if (line < edit.firstLine)
        return line;
    if (line >= edit.firstLine + edit.removedCount)
        return line + edit.insertedCount - edit.removedCount;
    return -1;
}

AlignmentConstraints movedConstraints(const AlignmentConstraints &constraints, const LineEdit &edit)
{
    AlignmentConstraints result;
    const bool leftEdited = edit.side == CompareSide::Left;
    // A line changed in place keeps its constraint.
    const bool inPlace = edit.removedCount == edit.insertedCount;
    for (ManualAlignment alignment : constraints.alignments) {
        int &line = leftEdited ? alignment.left : alignment.right;
        if (!inPlace)
            line = movedLine(line, edit);
        if (line >= 0)
            result.alignments.append(alignment);
    }
    for (IsolatedLines isolated : constraints.isolated) {
        if (isolated.side == edit.side && !inPlace) {
            const int last = isolated.firstLine + isolated.count;
            const int editEnd = edit.firstLine + edit.removedCount;
            if (last > edit.firstLine && isolated.firstLine < editEnd) {
                // Partly edited: what was not touched stays isolated.
                for (int line = isolated.firstLine; line < last; ++line) {
                    const int moved = movedLine(line, edit);
                    if (moved >= 0)
                        result.isolated.append({isolated.side, moved, 1});
                }
                continue;
            }
            isolated.firstLine = movedLine(isolated.firstLine, edit);
        }
        result.isolated.append(isolated);
    }
    return result;
}

bool matches(const ComparisonRow &row)
{
    return !row.isOrphan() && row.kind != DifferenceKind::Important;
}

} // namespace

LineVerdict compareWithEndings(const LineClassifier &classifier, const ComparedText &left, int leftLine,
                               const ComparedText &right, int rightLine)
{
    if (classifier.importance().compareLineEndings && left.ending(leftLine) != right.ending(rightLine))
        return {DifferenceKind::Important, false};
    if (left.lines.at(leftLine) == right.lines.at(rightLine))
        return {};
    return compareLines(classifier, {left.lines.at(leftLine), left.elementRanges(leftLine)},
                        {right.lines.at(rightLine), right.elementRanges(rightLine)});
}

DifferenceKind orphanKind(const LineClassifier &classifier, const ComparedText &text, int line, CompareSide side)
{
    if (classifier.importance().orphanLinesAlwaysImportant)
        return DifferenceKind::Important;
    const QString key = classifier.key(text.lines.at(line), text.elementRanges(line), side, false);
    return key.isEmpty() ? DifferenceKind::Unimportant : DifferenceKind::Important;
}

TextComparison::TextComparison(const ComparedText &left, const ComparedText &right,
                               const TextCompareSettings &settings)
    : m_left(left)
    , m_right(right)
    , m_settings(settings)
    , m_classifier(std::make_shared<LineClassifier>(settings.importance, settings.replacements))
{
}

ComparedLine TextComparison::classifiedLine(CompareSide side, int line) const
{
    const ComparedText &text = side == CompareSide::Left ? m_left : m_right;
    return {text.lines.at(line), text.elementRanges(line)};
}

ComparisonRow TextComparison::classified(const LinePair &pair) const
{
    ComparisonRow row{pair.left, pair.right};
    if (row.left < 0) {
        row.kind = orphanKind(*m_classifier, m_right, row.right, CompareSide::Right);
    } else if (row.right < 0) {
        row.kind = orphanKind(*m_classifier, m_left, row.left, CompareSide::Left);
    } else {
        const LineVerdict verdict = compareWithEndings(*m_classifier, m_left, row.left, m_right, row.right);
        row.kind = verdict.kind;
        row.replacement = verdict.replacement;
    }
    row.ignored = row.kind != DifferenceKind::Same
                  && ((row.left >= 0 && m_left.ignoredLines.contains(row.left))
                      || (row.right >= 0 && m_right.ignoredLines.contains(row.right)));
    return row;
}

std::vector<ComparisonRow> TextComparison::compareStretch(const LineStretch &stretch,
                                                          const CompareControl &control) const
{
    const std::vector<LinePair> pairs = alignLines(m_left, m_right, stretch, *m_classifier, m_settings.alignment,
                                                   m_settings.constraints, control);
    std::vector<ComparisonRow> rows;
    rows.reserve(pairs.size());
    for (const LinePair &pair : pairs) {
        if ((rows.size() & 255) == 0)
            reportProgress(control, int(70 + 30 * rows.size() / pairs.size()));
        rows.push_back(classified(pair));
    }
    return rows;
}

std::optional<TextComparison> TextComparison::compare(const ComparedText &left, const ComparedText &right,
                                                      const TextCompareSettings &settings,
                                                      const CompareControl &control)
{
    try {
        TextComparison result(left, right, settings);
        result.m_rows = std::make_shared<std::vector<ComparisonRow>>(
            result.compareStretch({0, left.count(), 0, right.count()}, control));
        reportProgress(control, 100);
        return result;
    } catch (const CompareCancelled &) {
        return std::nullopt;
    }
}

std::optional<TextComparison> TextComparison::afterEdit(const ComparedText &text, const LineEdit &edit,
                                                        const CompareControl &control) const
{
    const bool leftEdited = edit.side == CompareSide::Left;
    TextCompareSettings settings = m_settings;
    settings.constraints = movedConstraints(m_settings.constraints, edit);
    const ComparedText &left = leftEdited ? text : m_left;
    const ComparedText &right = leftEdited ? m_right : text;
    const ComparedText &before = leftEdited ? m_left : m_right;
    const int moved = edit.insertedCount - edit.removedCount;
    // Without alignment every later row changes; and an edit that does not fit
    // the text is no base to build on.
    if (m_settings.alignment.method == AlignmentMethod::Unaligned || edit.firstLine < 0 || edit.removedCount < 0
        || edit.firstLine + edit.removedCount > before.count() || before.count() + moved != text.count())
        return compare(left, right, settings, control);

    // The rows to compare again: those of the edit, widened to where the two
    // sides match again.
    const std::vector<ComparisonRow> &old = *m_rows;
    const int rowCount = int(old.size());
    int first = edit.firstLine < before.count() ? rowOfLine(edit.side, edit.firstLine) : rowCount;
    int last = edit.removedCount > 0 ? rowOfLine(edit.side, edit.firstLine + edit.removedCount - 1) + 1 : first;
    for (int far = first - rowsAroundEdit, matching = 0; first > 0; --first) {
        matching = matches(old[size_t(first - 1)]) ? matching + 1 : 0;
        if (matching > matchingRowsToStop && first <= far)
            break;
    }
    for (int far = last + rowsAroundEdit, matching = 0; last < rowCount; ++last) {
        matching = matches(old[size_t(last)]) ? matching + 1 : 0;
        if (matching > matchingRowsToStop && last >= far)
            break;
    }
    try {
        TextComparison result(left, right, settings);
        LineStretch stretch;
        for (int i = 0; i < first; ++i) {
            stretch.left0 += old[size_t(i)].left >= 0;
            stretch.right0 += old[size_t(i)].right >= 0;
        }
        int leftAfter = 0;
        int rightAfter = 0;
        for (int i = last; i < rowCount; ++i) {
            leftAfter += old[size_t(i)].left >= 0;
            rightAfter += old[size_t(i)].right >= 0;
        }
        stretch.left1 = left.count() - leftAfter;
        stretch.right1 = right.count() - rightAfter;
        std::vector<ComparisonRow> rows(old.begin(), old.begin() + first);
        const std::vector<ComparisonRow> again = result.compareStretch(stretch, control);
        rows.insert(rows.end(), again.begin(), again.end());
        for (int i = last; i < rowCount; ++i) {
            ComparisonRow row = old[size_t(i)];
            int &line = leftEdited ? row.left : row.right;
            if (line >= 0)
                line += moved;
            rows.push_back(row);
        }
        result.m_rows = std::make_shared<std::vector<ComparisonRow>>(std::move(rows));
        return result;
    } catch (const CompareCancelled &) {
        return std::nullopt;
    }
}

QList<LineDifference> TextComparison::differences(int row) const
{
    if (row < 0 || row >= int(m_rows->size()))
        return {};
    const ComparisonRow &shown = (*m_rows)[size_t(row)];
    if (shown.kind == DifferenceKind::Same)
        return {};
    if (shown.isOrphan()) {
        LineDifference whole;
        whole.kind = shown.kind;
        if (shown.left >= 0)
            whole.leftLength = int(m_left.lines.at(shown.left).size());
        else
            whole.rightLength = int(m_right.lines.at(shown.right).size());
        return {whole};
    }
    QList<LineDifference> result = lineDifferences(*m_classifier, classifiedLine(CompareSide::Left, shown.left),
                                                   classifiedLine(CompareSide::Right, shown.right));
    // The ending is a difference behind the last character.
    if (m_settings.importance.compareLineEndings && m_left.ending(shown.left) != m_right.ending(shown.right)) {
        result.append({int(m_left.lines.at(shown.left).size()), 0, int(m_right.lines.at(shown.right).size()), 0,
                       DifferenceKind::Important, false});
    }
    return result;
}

int TextComparison::rowOfLine(CompareSide side, int line) const
{
    if (line < 0)
        return -1;
    const auto lineOf = [side](const ComparisonRow &row) { return side == CompareSide::Left ? row.left : row.right; };
    const auto found = std::ranges::find(*m_rows, line, lineOf);
    return found == m_rows->end() ? -1 : int(found - m_rows->begin());
}

} // namespace chrono_compare
