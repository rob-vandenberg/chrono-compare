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

#include "tablecompare/table_rows.h"
#include "tablecompare/table_values.h"

// --- Version ------------------------------------------------------------
// table_detection.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// How the cells stand in these lines: as the format says, or found out when it says so.
TableRecordSyntax tableSyntaxFor(const TableFormatSettings& settings, const TextLines& lines);

// Whether the first row holds the names of the columns.
bool firstRowHoldsNames(const TableFormatSettings& settings, const TableSheet& sheet, const TableValueReader& reader);

} // namespace chrono_compare
