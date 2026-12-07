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

#include "formats/grammar_classifier.h"

#include <algorithm>
#include <limits>

// --- Version ------------------------------------------------------------
// grammar_classifier.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

struct ColumnRange
{
    qsizetype start = 0;
    qsizetype end = 0;
};

ColumnRange columnsOf(const GrammarItem& item, qsizetype lineLength)
{
    const qsizetype start = std::clamp<qsizetype>(item.firstColumn - 1, 0, lineLength);
    const qsizetype end = item.toEndOfLine ? lineLength : std::clamp<qsizetype>(item.lastColumn, 0, lineLength);
    return {start, std::max(start, end)};
}

} // namespace

struct GrammarClassifier::Line
{
    QString text;
    bool isFirst = false;
};

GrammarClassifier::GrammarClassifier(const Grammar& grammar)
    : m_grammar(grammar), m_elementNames(grammarElementNames(grammar))
{
    for (const GrammarItem& item : grammar) {
        Item ready;
        ready.element = static_cast<int>(m_elementNames.indexOf(item.element));
        switch (item.kind) {
        case GrammarItemKind::List:
            ready.start = GrammarTextFinder(item.tokens, item.regularExpression, item.matchCase, GrammarTextFinder::Words::Whole);
            break;
        case GrammarItemKind::Columns:
            m_hasColumns = true;
            break;
        case GrammarItemKind::Delimited:
            ready.end = GrammarTextFinder({item.endText}, item.regularExpression, item.matchCase, GrammarTextFinder::Words::Anywhere);
            ready.hasEscape = !item.escapeCharacter.isEmpty();
            if (ready.hasEscape) {
                ready.escape = item.escapeCharacter[0];
                ready.endIsEscape = item.endText == QString(ready.escape);
            }
            [[fallthrough]];
        case GrammarItemKind::Basic:
        case GrammarItemKind::Lines:
            ready.start = GrammarTextFinder({item.text}, item.regularExpression, item.matchCase, GrammarTextFinder::Words::Anywhere);
            break;
        }
        m_items.push_back(std::move(ready));
    }
}

// Where the item that began before from ends. ended is false when it goes on in the next line.
qsizetype GrammarClassifier::findEnd(const Line& line, int item, qsizetype from, bool& ended) const
{
    const Item& ready = m_items[static_cast<std::size_t>(item)];
    const QString& text = line.text;
    const bool endsWithLine = m_grammar[item].stopAtEndOfLine;
    ended = true;
    GrammarFoundText end = ready.end.find(text, from);
    while (true) {
        if (end.found() && end.start < from) {
            end = ready.end.find(text, from);
        }
        const qsizetype escape = ready.hasEscape ? text.indexOf(ready.escape, from) : -1;
        if (escape < 0 || (end.found() && end.start < escape)) {
            break;
        }
        if (escape + 1 >= text.size() && !ready.endIsEscape) {
            // An escaped line ending: the element goes on in the next line.
            ended = false;
            return text.size();
        }
        if (ready.endIsEscape && (escape + 1 >= text.size() || text[escape + 1] != ready.escape)) {
            break; // a single one is the end, a double one is not
        }
        from = escape + 2;
        if (from >= text.size()) {
            end = {};
            break;
        }
    }
    if (end.found() && end.start >= from) {
        return end.end();
    }
    ended = endsWithLine || ready.end.isEmpty();
    return text.size();
}

GrammarFoundText GrammarClassifier::findStart(const Line& line, int item, qsizetype from) const
{
    const GrammarItemKind kind = m_grammar[item].kind;
    if (kind == GrammarItemKind::Columns || kind == GrammarItemKind::Lines) {
        return {};
    }
    while (true) {
        const GrammarFoundText found = m_items[static_cast<std::size_t>(item)].start.find(line.text, from);
        if (!found.found() || !m_hasColumns) {
            return found;
        }
        // Text inside a column range that stands higher in the list starts nothing.
        qsizetype after = -1;
        for (int other = 0; other < item; ++other) {
            if (m_grammar[other].kind == GrammarItemKind::Columns) {
                const ColumnRange range = columnsOf(m_grammar[other], line.text.size());
                if (found.start >= range.start && found.start < range.end) {
                    after = std::max(after, range.end);
                }
            }
        }
        if (after < 0) {
            return found;
        }
        from = after;
    }
}

void GrammarClassifier::classifyText(const Line& line, qsizetype from, ClassifiedLine& result) const
{
    const int count = static_cast<int>(m_grammar.size());
    // The next place of every item, found once and kept until the scan has passed it.
    constexpr qsizetype notSearched = -1;
    constexpr qsizetype nowhere = std::numeric_limits<qsizetype>::max();
    std::vector<GrammarFoundText> next(static_cast<std::size_t>(count), GrammarFoundText{notSearched, 0});

    while (from < line.text.size()) {
        int best = -1;
        qsizetype bestStart = nowhere;
        for (int item = 0; item < count; ++item) {
            GrammarFoundText& found = next[static_cast<std::size_t>(item)];
            if (found.start < from) {
                found = findStart(line, item, from);
                if (!found.found()) {
                    found.start = nowhere;
                }
            }
            if (found.start < bestStart) {
                best = item;
                bestStart = found.start;
            }
        }
        if (best < 0) {
            return;
        }
        qsizetype end = next[static_cast<std::size_t>(best)].end();
        if (m_grammar[best].kind == GrammarItemKind::Delimited) {
            bool ended = true;
            end = findEnd(line, best, end, ended);
            if (!ended) {
                result.next = {best, 0};
            }
        }
        result.runs.push_back({bestStart, end - bestStart, best, m_items[static_cast<std::size_t>(best)].element});
        from = end;
    }
}

// Column ranges win from the items below them in the list.
void GrammarClassifier::overlayColumns(const Line& line, std::vector<GrammarRun>& runs) const
{
    for (int item = static_cast<int>(m_grammar.size()) - 1; item >= 0; --item) {
        if (m_grammar[item].kind != GrammarItemKind::Columns) {
            continue;
        }
        const ColumnRange range = columnsOf(m_grammar[item], line.text.size());
        if (range.start == range.end) {
            continue;
        }
        std::vector<GrammarRun> merged;
        qsizetype free = range.start; // what of the range is not given away yet
        const auto take = [&](qsizetype end) {
            if (end > free) {
                merged.push_back({free, end - free, item, m_items[static_cast<std::size_t>(item)].element});
            }
        };
        for (const GrammarRun& run : runs) {
            const qsizetype runEnd = run.start + run.length;
            if (runEnd <= range.start) {
                merged.push_back(run);
                continue;
            }
            if (run.start >= range.end) {
                take(range.end);
                free = range.end;
                merged.push_back(run);
                continue;
            }
            if (run.item < item) {
                take(run.start);
                free = std::max(free, std::min(runEnd, range.end));
                merged.push_back(run);
                continue;
            }
            if (run.start < range.start) {
                merged.push_back({run.start, range.start - run.start, run.item, run.element});
            }
            if (runEnd > range.end) {
                take(range.end);
                free = range.end;
                merged.push_back({range.end, runEnd - range.end, run.item, run.element});
            }
        }
        take(range.end);
        runs = std::move(merged);
    }
}

// The Lines item above beforeItem that starts at this line, or -1.
int GrammarClassifier::startedLines(const QString& line, int beforeItem, bool isFirstLine) const
{
    for (int item = 0; item < beforeItem; ++item) {
        const GrammarItem& candidate = m_grammar[item];
        if (candidate.kind == GrammarItemKind::Lines
            && ((candidate.orFirstLine && isFirstLine)
                || m_items[static_cast<std::size_t>(item)].start.find(line, 0).found())) {
            return item;
        }
    }
    return -1;
}

ClassifiedLine GrammarClassifier::classify(const QString& line, GrammarState state, bool isFirstLine) const
{
    ClassifiedLine result;
    if (m_grammar.isEmpty()) {
        return result;
    }
    const Line ready{readableByGrammar(line), isFirstLine};
    const int count = static_cast<int>(m_grammar.size());
    const bool goesOn = state.item >= 0 && state.item < count;

    int lines = -1;
    int remaining = 0;
    if (goesOn && state.remainingLines > 0) {
        lines = state.item;
        remaining = state.remainingLines;
    } else if (lines = startedLines(ready.text, goesOn ? state.item : count, isFirstLine); lines >= 0) {
        remaining = std::max(1, m_grammar[lines].lineCount);
    }
    if (lines >= 0) {
        if (!ready.text.isEmpty()) {
            result.runs.push_back(
                {0, ready.text.size(), lines, m_items[static_cast<std::size_t>(lines)].element});
        }
        if (remaining > 1) {
            result.next = {lines, remaining - 1};
        }
        return result;
    }

    qsizetype from = 0;
    if (goesOn && m_grammar[state.item].kind == GrammarItemKind::Delimited) {
        bool ended = true;
        from = findEnd(ready, state.item, 0, ended);
        if (from > 0) {
            result.runs.push_back({0, from, state.item, m_items[static_cast<std::size_t>(state.item)].element});
        }
        if (!ended) {
            result.next = state;
            from = ready.text.size();
        }
    }
    classifyText(ready, from, result);
    if (m_hasColumns) {
        overlayColumns(ready, result.runs);
    }
    return result;
}

} // namespace chrono_compare
