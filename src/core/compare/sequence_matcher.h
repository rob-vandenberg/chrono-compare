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

#include <QtGlobal>

#include <span>
#include <vector>

// --- Version ------------------------------------------------------------
// sequence_matcher.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

// A run of equal items: `length` items from `left` and from `right`.
struct MatchBlock
{
    qint64 left = 0;
    qint64 right = 0;
    qint64 length = 0;
    qint64 weight = 0;
};

// The longest common subsequence, as runs in ascending order, by the
// algorithm of E. Myers in linear space. When two sequences are so different
// that a split would take more than `maximumDepth` edits, the best split found
// so far is used, so that the time stays bounded.
std::vector<MatchBlock> myersMatches(std::span<const int> left, std::span<const int> right, int maximumDepth,
                                     const CompareControl &control);

// The chain of blocks that ascends on both sides, does not overlap and has the
// largest total weight.
std::vector<MatchBlock> heaviestChain(std::vector<MatchBlock> blocks);

} // namespace chrono_compare
