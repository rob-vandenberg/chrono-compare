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

#include "textcompare/copy_lines.h"

// --- Version ------------------------------------------------------------
// copy_lines.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Replacing lines of a file for others
// v0.0.12: Initial release

namespace chrono_compare {

bool replaceFileLines(TextDocument& document, int first, int count, TextLines lines)
{
    const int end = first + count;
    const int fileLines = document.fileLineCount();
    // The last line of the file has an ending when an empty end stands behind it.
    const bool endsWithEnding = fileLines < document.lineCount();
    const auto giveEndings = [&document](TextLines& given, bool alsoLast) {
        for (size_t i = 0; i < given.size(); ++i) {
            if (given[i].ending == LineEnding::None && (alsoLast || i + 1 < given.size())) {
                given[i].ending = document.newLineEnding();
            }
        }
    };
    TextRange range{{first, 0}, {end, 0}};
    if (end < fileLines) {
        giveEndings(lines, true);
        lines.push_back({});
    } else {
        // The end of the file becomes as the lines end.
        giveEndings(lines, false);
        range.end = document.end();
        if (first >= fileLines && !endsWithEnding && fileLines > 0) {
            if (lines.empty()) {
                return false;
            }
            range.start = document.end();
            lines.insert(lines.begin(), TextLine{{}, document.newLineEnding()});
        }
        if (lines.empty() || lines.back().ending != LineEnding::None) {
            lines.push_back({});
        }
    }
    if (document.fragment(range) == lines) {
        return false;
    }
    document.replace(range, lines);
    return true;
}

bool copyRows(const TextComparison& comparison, CompareSide from, const QList<RowRange>& ranges,
              const TextDocument& source, TextDocument& target)
{
    const std::vector<ComparisonRow>& rows = comparison.rows();
    const bool leftToRight = from == CompareSide::Left;
    const auto sourceLine = [leftToRight](const ComparisonRow& row) { return leftToRight ? row.left : row.right; };
    const auto targetLine = [leftToRight](const ComparisonRow& row) { return leftToRight ? row.right : row.left; };
    const bool keepEndings = comparison.settings().importance.compareLineEndings;

    bool changed = false;
    // Undone, the caret is where the first of them went.
    TextPosition place;
    for (int row = 0; !ranges.isEmpty() && row < std::min(ranges.first().firstRow, int(rows.size())); ++row) {
        place.line += targetLine(rows[size_t(row)]) >= 0 ? 1 : 0;
    }
    target.beginGroup({place, place});
    // From the bottom up, so that the lines above keep their numbers.
    for (auto range = ranges.rbegin(); range != ranges.rend(); ++range) {
        TextLines lines;
        int first = -1;
        int count = 0;
        const int end = std::min(range->firstRow + range->rowCount, int(rows.size()));
        for (int row = range->firstRow; row < end; ++row) {
            if (const int line = sourceLine(rows[size_t(row)]); line >= 0) {
                TextLine copied{source.line(line), source.ending(line)};
                if (copied.ending != LineEnding::None && !keepEndings) {
                    copied.ending = target.newLineEnding();
                }
                lines.push_back(std::move(copied));
            }
            if (const int line = targetLine(rows[size_t(row)]); line >= 0) {
                first = first < 0 ? line : first;
                ++count;
            }
        }
        if (first < 0) {
            // Behind the last line above that the target has.
            first = 0;
            for (int row = range->firstRow - 1; row >= 0 && first == 0; --row) {
                first = targetLine(rows[size_t(row)]) + 1;
            }
        }
        changed = replaceFileLines(target, first, count, std::move(lines)) || changed;
    }
    target.endGroup({place, place});
    return changed;
}

} // namespace chrono_compare
