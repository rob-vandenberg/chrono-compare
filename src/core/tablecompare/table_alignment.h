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

#include "tablecompare/table_comparison.h"

// --- Version ------------------------------------------------------------
// table_alignment.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

struct TableAlignmentRequest
{
    const TableSheet& left;
    const TableSheet& right;
    const std::vector<TableComparedColumn>& columns;
    const TableCellComparer& comparer;
    TableRowAlignment settings{};
    QList<ManualAlignment> manual{};
};

// Puts the rows beside each other: by their keys when a column is one, otherwise as the settings say.
// Throws CompareCancelled.
std::vector<TableComparedRow> alignTableRows(const TableAlignmentRequest& request, const CompareControl& control);

} // namespace chrono_compare
