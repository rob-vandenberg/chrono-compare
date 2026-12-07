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

#include "files/text_lines.h"
#include "tablecompare/table_record.h"

#include <functional>
#include <stop_token>
#include <vector>

// --- Version ------------------------------------------------------------
// table_rows.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// One row as it stands in the file.
struct TableRow
{
    QString text{};
    LineEnding ending = LineEnding::LineFeed;
    bool edited = false; // since it was read or saved
};

// One table of a file.
struct TableSheet
{
    QString name{};
    TableRecordSyntax syntax{};
    int headerRows = 0; // 1: the first row holds the names of the columns
    std::vector<TableRow> rows{};

    QStringList cells(int row) const { return syntax.cells(rows[size_t(row)].text); }
    QStringList columnNames() const { return headerRows > 0 && !rows.empty() ? cells(0) : QStringList(); }
    int columnCount() const;
};

// Joins the lines that belong to one record: those within a quoted cell.
std::vector<TableRow> rowsOfLines(TextLines lines, const TableRecordSyntax& syntax, const std::stop_token& stop = {});

// A, B, ... Z, AA, AB, ...
QString columnLetter(int column);

} // namespace chrono_compare
