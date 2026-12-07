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

#include <chrono>

// --- Version ------------------------------------------------------------
// xls_tables.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

// The program that reads .xls files as a child, see xls_child.h. Its place is the running program's own, unless
// another one is named: the tests are programs of their own.
struct XlsChildProgram
{
    QString path{};
    std::chrono::milliseconds mostTime = std::chrono::minutes(2);

    static XlsChildProgram& instance();
};

// The sheets of an .xls file, hidden ones too. Throws SpreadsheetProblem. Waits for the child.
std::vector<TableSheet> xlsTables(const QString& path, const TableValueReader& region, const std::stop_token& stop);

} // namespace chrono_compare
