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
#include "sequence_matcher.h"

#include <functional>
#include <span>
#include <vector>

// --- Version ------------------------------------------------------------
// line_matchers.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

// The lines of one stretch as numbers: equal lines have the same number.
struct LineNumbers
{
    std::span<const int> left;
    std::span<const int> right;
    std::span<const int> leftWeights; // how much a match of the line is worth, at least 1
};

// Successively smaller sections that occur once on each side, then single
// lines, then the rest of every gap. A match further than the skew tolerance
// from the matches around it is not looked for.
std::vector<MatchBlock> matchStandard(const LineNumbers &lines, int skewTolerance, const CompareControl &control);

std::vector<MatchBlock> matchMyers(const LineNumbers &lines, const CompareControl &control);

// Bram Cohen's patience: lines that occur once on each side first.
std::vector<MatchBlock> matchPatience(const LineNumbers &lines, const CompareControl &control);

// Lines that are on one side only can often be placed differently with the
// same matches, as when a function was inserted among others that all end
// alike. Moves every such gap to its best place: the one with the highest
// score, and of equal ones the lowest in the file. `score` is asked about the
// lines [first, last) of the left or the right.
void placeGaps(std::vector<MatchBlock> &matches, const LineNumbers &lines,
               const std::function<int(bool onLeft, qint64 first, qint64 last)> &score);

} // namespace chrono_compare
