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

#include "tablecompare/spreadsheet_package.h"
#include "tablecompare/table_rows.h"
#include "tablecompare/table_values.h"

// --- Version ------------------------------------------------------------
// xlsx_tables.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

// The sheets of an .xlsx or .xlsm file, in the order of its tabs. Throws SpreadsheetProblem.
std::vector<TableSheet> xlsxTables(SpreadsheetPackage& package, const QString& workbook, const TableValueReader& region);

// Where the relationships part of `source` says the part of this type is; empty when nowhere.
QString relatedPart(const QByteArray& relationships, QLatin1StringView typeEnd, const QString& source);

} // namespace chrono_compare
