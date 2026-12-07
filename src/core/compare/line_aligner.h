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
#include "line_classifier.h"

#include <vector>

// --- Version ------------------------------------------------------------
// line_aligner.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

// Two lines side by side; -1 on one side means nothing is beside the line.
struct LinePair
{
    int left = -1;
    int right = -1;
};

// The lines [left0, left1) of one side and [right0, right1) of the other.
struct LineStretch
{
    int left0 = 0;
    int left1 = 0;
    int right0 = 0;
    int right1 = 0;
};

// The manual alignments that hold: inside the stretch, ascending, not
// crossing. Of two that cross, the later in the list is kept.
QList<ManualAlignment> effectiveAlignments(const AlignmentConstraints &constraints, const LineStretch &stretch);

// Aligns a stretch of two texts. Every line of it is in exactly one pair.
// Throws CompareCancelled.
std::vector<LinePair> alignLines(const ComparedText &left, const ComparedText &right, const LineStretch &stretch,
                                 const LineClassifier &classifier, const AlignmentSettings &settings,
                                 const AlignmentConstraints &constraints, const CompareControl &control);

} // namespace chrono_compare
