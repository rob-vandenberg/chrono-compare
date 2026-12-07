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

#include <QString>

#include <vector>

// --- Version ------------------------------------------------------------
// line_similarity.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

// Pairs the lines of one gap by how alike they are. `budget` is the number of
// line pairs that may still be looked at in this comparison; a gap too large
// for it is only searched near its diagonal. Lines further apart than the skew
// tolerance, seen from the start and from the end of the gap, are not paired.
std::vector<MatchBlock> matchSimilarLines(const std::vector<QString> &left, const std::vector<QString> &right,
                                          int skewTolerance, qint64 &budget, const CompareControl &control);

} // namespace chrono_compare
