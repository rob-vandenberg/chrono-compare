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

#include "compare/difference_sections.h"

#include <optional>

// --- Version ------------------------------------------------------------
// difference_navigation.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

// Where the search for the next or previous difference text starts when the
// caret is in a row: passed is what starts before the caret, and the one the
// caret was brought to.
DifferencePosition differenceSearchStart(const TextComparison& comparison, int row, int column, bool left,
                                         bool forward, const std::optional<DifferencePosition>& visited);

} // namespace chrono_compare
