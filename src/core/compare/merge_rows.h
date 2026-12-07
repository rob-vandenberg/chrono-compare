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

#include "compare_control.h"
#include "text_compare_settings.h"
#include "text_comparison.h"

#include <optional>
#include <vector>

// --- Version ------------------------------------------------------------
// merge_rows.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

// What the left and the right made of the center.
enum class MergeChange {
    Unchanged,
    SameChange,      // both sides changed it, alike
    LeftChange,
    RightChange,
    DifferentChange, // both sides changed it, differently
};

// One row of the merge: up to three lines side by side, -1 where there is none.
struct MergeRow
{
    int left = -1;
    int center = -1;
    int right = -1;
    MergeChange change = MergeChange::Unchanged;
    bool conflict = false;
    bool important = false; // the change is important by the rules
};

struct MergeSettings
{
    AlignmentSettings alignment;
    ImportanceSettings importance;
    // Without a center only leftRight counts; with one, the other two, in
    // which the center is the left side.
    AlignmentConstraints leftRight;
    AlignmentConstraints centerLeft;
    AlignmentConstraints centerRight;
    // Only different change lines: a line is a conflict when both sides changed
    // it. Otherwise changes of the two sides are one conflict when at most
    // `conflictDistance` lines are between them.
    bool onlyDifferentChangeLines = false;
    int conflictDistance = 2;
    bool ignoreUnimportant = false;
};

struct MergeSources
{
    ComparedText left;
    std::optional<ComparedText> center;
    ComparedText right;
};

// Aligns and classifies the sources. Empty when the job was cancelled.
std::optional<std::vector<MergeRow>> mergeRows(const MergeSources &sources, const MergeSettings &settings,
                                               const CompareControl &control = {});

} // namespace chrono_compare
