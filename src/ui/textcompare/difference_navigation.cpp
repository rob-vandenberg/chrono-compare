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

#include "textcompare/difference_navigation.h"

#include <climits>

// --- Version ------------------------------------------------------------
// difference_navigation.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

DifferencePosition differenceSearchStart(const TextComparison& comparison, int row, int column, bool left,
                                         bool forward, const std::optional<DifferencePosition>& visited)
{
    DifferencePosition from{std::max(0, row), -1};
    if (row < 0) {
        return from;
    }
    const QList<LineDifference> differences = comparison.differences(row);
    const auto startOf = [&differences, left](int index) {
        return left ? differences.at(index).leftStart : differences.at(index).rightStart;
    };
    if (forward) {
        for (int i = 0; i < differences.size(); ++i) {
            if (startOf(i) > column || (startOf(i) == column && visited != DifferencePosition{row, i})) {
                break;
            }
            from.difference = i;
        }
    } else {
        from.difference = INT_MAX;
        for (int i = int(differences.size()) - 1; i >= 0 && startOf(i) >= column; --i) {
            from.difference = i;
        }
    }
    return from;
}

} // namespace chrono_compare
