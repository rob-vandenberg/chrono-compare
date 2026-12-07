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

#include "textdocument/comparison_rows.h"

#include "textdocument/text_document.h"

// --- Version ------------------------------------------------------------
// comparison_rows.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

ComparedLineEnding comparedEnding(LineEnding ending)
{
    switch (ending) {
    case LineEnding::LineFeed:
        return ComparedLineEnding::Lf;
    case LineEnding::CarriageReturnLineFeed:
        return ComparedLineEnding::CrLf;
    case LineEnding::CarriageReturn:
        return ComparedLineEnding::Cr;
    case LineEnding::None:
    case LineEnding::Artificial:
        break;
    }
    return ComparedLineEnding::None;
}

std::vector<char> shownRows(const std::vector<ComparisonRow>& rows, const ComparisonRowFilter& filter)
{
    using Show = ComparisonRowFilter::Show;
    const size_t count = rows.size();
    std::vector<char> shown(count, filter.show == Show::All);
    if (filter.show == Show::All || filter.show == Show::None) {
        return shown;
    }
    const size_t around = filter.context && filter.show == Show::Differences ? size_t(filter.contextLines) : 0;
    size_t shownBelow = 0; // how many rows after a difference are still shown
    for (size_t i = 0; i < count; ++i) {
        const bool differs = rows[i].effectiveKind(filter.ignoreUnimportant) != DifferenceKind::Same;
        if (filter.show == Show::Same) {
            shown[i] = !differs;
        } else if (differs) {
            for (size_t j = i - std::min(i, around); j <= i; ++j) {
                shown[j] = 1;
            }
            shownBelow = around;
        } else if (shownBelow > 0) {
            shown[i] = 1;
            --shownBelow;
        }
    }
    return shown;
}

} // namespace

ComparedText comparedText(const TextDocument& document)
{
    ComparedText text;
    const int count = document.fileLineCount();
    text.lines.reserve(count);
    text.endings.reserve(count);
    for (int line = 0; line < count; ++line) {
        text.lines.append(document.line(line));
        text.endings.append(comparedEnding(document.ending(line)));
    }
    return text;
}

LineEdit comparedEdit(const TextDocument& document, CompareSide side, const TextChange& change, int linesBefore)
{
    // The empty end behind the last line ending is not a line of the file.
    const int linesNow = document.fileLineCount();
    const int first = std::min({change.firstLine(), linesBefore, linesNow});
    return {side, first, std::min(change.firstLine() + change.removedLines(), linesBefore) - first,
            std::min(change.firstLine() + change.insertedLines(), linesNow) - first};
}

std::vector<AlignedRow> comparisonRows(const TextComparison& comparison, const ComparisonRowFilter& filter,
                                       const TextDocument& left, const TextDocument& right)
{
    const std::vector<ComparisonRow>& source = comparison.rows();
    const std::vector<char> shown = shownRows(source, filter);
    std::vector<AlignedRow> rows;
    rows.reserve(source.size() + 1);
    for (size_t i = 0; i < source.size();) {
        size_t end = i;
        while (end < source.size() && !shown[end]) {
            ++end;
        }
        if (end > i && !filter.expanded.contains(int(i))) {
            if (filter.showFilteredLineCounts) {
                AlignedRow row;
                row.source = int(i);
                row.hidden = int(end - i);
                rows.push_back(row);
            }
            i = end;
            continue;
        }
        for (end = std::max(end, i + 1); i < end; ++i) {
            AlignedRow row;
            row.lines[0] = source[i].left;
            row.lines[1] = source[i].right;
            row.source = int(i);
            rows.push_back(row);
        }
    }
    AlignedRow last;
    last.lines[0] = left.isEndLine(left.lineCount() - 1) ? left.lineCount() - 1 : -1;
    last.lines[1] = right.isEndLine(right.lineCount() - 1) ? right.lineCount() - 1 : -1;
    if (last.lines[0] >= 0 || last.lines[1] >= 0) {
        rows.push_back(last);
    }
    return rows;
}

QList<ThumbnailLine> thumbnailOfRows(const TextComparison& comparison, const std::vector<AlignedRow>& rows,
                                     bool ignoreUnimportant)
{
    QList<ThumbnailLine> lines;
    lines.reserve(qsizetype(rows.size()));
    for (const AlignedRow& row : rows) {
        ThumbnailLine line{DifferenceKind::Same, row.lines[0] >= 0, row.lines[1] >= 0};
        if (row.hidden == 0 && row.source >= 0 && size_t(row.source) < comparison.rows().size()) {
            line.kind = comparison.rows()[size_t(row.source)].effectiveKind(ignoreUnimportant);
        }
        lines.append(line);
    }
    return lines;
}

} // namespace chrono_compare
