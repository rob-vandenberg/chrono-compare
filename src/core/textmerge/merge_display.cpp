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

#include "textmerge/merge_display.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// merge_display.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

namespace {

bool isShown(MergeState state, MergeRowFilter::Show show)
{
    using Show = MergeRowFilter::Show;
    switch (show) {
    case Show::All:
        return true;
    case Show::Changes:
        return state != MergeState::Unchanged;
    case Show::Conflicts:
        return state == MergeState::Conflict;
    case Show::LeftChanges:
        return state != MergeState::Unchanged && state != MergeState::RightChange;
    case Show::RightChanges:
        return state != MergeState::Unchanged && state != MergeState::LeftChange;
    case Show::Mergeable:
        return state != MergeState::Unchanged && state != MergeState::Conflict;
    case Show::Unchanged:
        return state == MergeState::Unchanged;
    case Show::None:
        break;
    }
    return false;
}

std::vector<char> shownRows(const TextMerge& merge, const MergeRowFilter& filter)
{
    using Show = MergeRowFilter::Show;
    const int count = int(merge.rows().size());
    std::vector<char> shown(size_t(count), 0);
    const bool hasContext = filter.context && filter.show != Show::All && filter.show != Show::Unchanged
        && filter.show != Show::None;
    const int around = hasContext ? filter.contextLines : 0;
    int shownBelow = 0;
    for (int row = 0; row < count; ++row) {
        if (isShown(shownMergeState(merge, row, filter), filter.show)) {
            for (int before = std::max(0, row - around); before <= row; ++before) {
                shown[size_t(before)] = 1;
            }
            shownBelow = around;
        } else if (shownBelow > 0) {
            shown[size_t(row)] = 1;
            --shownBelow;
        }
    }
    return shown;
}

} // namespace

MergeState shownMergeState(const TextMerge& merge, int row, const MergeRowFilter& filter)
{
    const MergeState state = merge.state(row);
    if (filter.ignoreUnimportant && !merge.rows()[size_t(row)].important) {
        return MergeState::Unchanged;
    }
    if (filter.ignoreSameChanges && state == MergeState::SameChange) {
        return MergeState::Unchanged;
    }
    return state;
}

QList<MergeSection> shownMergeSections(const TextMerge& merge, const MergeRowFilter& filter)
{
    QList<MergeSection> sections;
    for (int row = 0; row < int(merge.rows().size()); ++row) {
        const MergeState state = shownMergeState(merge, row, filter);
        if (!sections.isEmpty() && sections.last().state == state) {
            ++sections.last().rowCount;
        } else {
            sections.append({row, 1, state});
        }
    }
    return sections;
}

int mergeSectionAt(const QList<MergeSection>& sections, int row)
{
    const auto found = std::ranges::lower_bound(sections, row, {}, &MergeSection::lastRow);
    return row >= 0 && found != sections.end() && found->firstRow <= row ? int(found - sections.begin()) : -1;
}

std::vector<AlignedRow> mergeDisplayRows(const MergeOutput& output, const MergeRowFilter& filter,
                                         const std::array<const TextDocument*, mergeSideCount>& documents)
{
    const TextMerge& merge = output.merge();
    const std::vector<char> shown = shownRows(merge, filter);
    const int count = int(merge.rows().size());
    const int outputLines = documents[MergeOutputSide]->fileLineCount();
    std::vector<AlignedRow> rows;
    rows.reserve(size_t(count) + 1);
    int line = 0; // of the output
    for (int row = 0; row < count;) {
        int end = row;
        while (end < count && !shown[size_t(end)]) {
            ++end;
        }
        if (end > row && !filter.expanded.contains(row)) {
            if (filter.showFilteredLineCounts) {
                AlignedRow hidden;
                hidden.source = row;
                hidden.hidden = end - row;
                rows.push_back(hidden);
            }
            while (line < outputLines && output.rowOfLine(line) < end) {
                ++line;
            }
            row = end;
            continue;
        }
        for (end = std::max(end, row + 1); row < end; ++row) {
            const MergeRow& source = merge.rows()[size_t(row)];
            AlignedRow made;
            made.source = row;
            made.lines = {source.left, source.center, source.right, -1};
            if (line < outputLines && output.rowOfLine(line) == row) {
                made.lines[MergeOutputSide] = line++;
            }
            rows.push_back(made);
            // More lines of the output than there are rows for them.
            while (line < outputLines && output.rowOfLine(line) == row) {
                AlignedRow more;
                more.source = row;
                more.lines[MergeOutputSide] = line++;
                rows.push_back(more);
            }
        }
    }
    AlignedRow last;
    bool hasEnd = false;
    for (int side = 0; side < mergeSideCount; ++side) {
        const TextDocument& document = *documents[size_t(side)];
        if (document.isEndLine(document.lineCount() - 1)) {
            last.lines[size_t(side)] = document.lineCount() - 1;
            hasEnd = true;
        }
    }
    // Without any row the output is what was typed into it.
    for (; count == 0 && line < outputLines; ++line) {
        AlignedRow more;
        more.lines[MergeOutputSide] = line;
        rows.push_back(more);
    }
    if (hasEnd) {
        rows.push_back(last);
    }
    return rows;
}

} // namespace chrono_compare
