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

#pragma once

#include "textdocument/aligned_rows.h"
#include "textmerge/merge_output.h"

#include <QSet>

// --- Version ------------------------------------------------------------
// merge_display.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

// The sides of the rows of a merge.
enum MergeSide { MergeLeft, MergeCenter, MergeRight, MergeOutputSide };
inline constexpr int mergeSideCount = 4;

// Which rows of a merge are shown, and what counts as a change.
struct MergeRowFilter
{
    enum class Show { All, Changes, Conflicts, LeftChanges, RightChanges, Mergeable, Unchanged, None };

    Show show = Show::All;
    bool context = false;
    int contextLines = 6;
    bool ignoreUnimportant = false;
    bool ignoreSameChanges = false;
    bool showFilteredLineCounts = true;
    QSet<int> expanded; // the first rows of hidden stretches the person opened
};

// What a row counts as in the display and in navigation.
MergeState shownMergeState(const TextMerge& merge, int row, const MergeRowFilter& filter);

// The runs of rows in the same shown state, the unchanged ones too.
QList<MergeSection> shownMergeSections(const TextMerge& merge, const MergeRowFilter& filter);
// The index of the section that holds a row; -1 when there is none.
int mergeSectionAt(const QList<MergeSection>& sections, int row);

// The rows to show, with a last one for the ends of the files.
std::vector<AlignedRow> mergeDisplayRows(const MergeOutput& output, const MergeRowFilter& filter,
                                         const std::array<const TextDocument*, mergeSideCount>& documents);

} // namespace chrono_compare
