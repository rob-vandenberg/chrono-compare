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

#include "tablecompare/spreadsheet_tables.h"

#include "tablecompare/spreadsheet_package.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// spreadsheet_tables.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

// A character no cell holds: what a spreadsheet cannot show cannot be typed into it either.
constexpr QChar cellSeparator(u'\x1f');
// In characters, with some for each row.
constexpr qint64 mostRoom = qint64(256) * 1024 * 1024;
constexpr qint64 roomOfRow = 32;

} // namespace

void SpreadsheetTables::beginSheet(const QString& name)
{
    if (m_sheets.size() >= mostSheets) {
        tooLargeSpreadsheet();
    }
    TableSheet sheet;
    sheet.name = name;
    sheet.syntax.delimiters = QString(cellSeparator);
    sheet.syntax.trims = false;
    m_sheets.push_back(std::move(sheet));
}

void SpreadsheetTables::setRow(int row, QStringList cells, int times)
{
    while (!cells.isEmpty() && cells.last().isEmpty()) {
        cells.removeLast();
    }
    if (cells.isEmpty()) {
        return;
    }
    if (row < 0 || times < 1 || row > mostRows - times || cells.size() > mostColumns) {
        tooLargeSpreadsheet();
    }
    std::vector<TableRow>& rows = m_sheets.back().rows;
    // Looked at before they are joined: one long text may stand in all of them.
    qint64 length = 0;
    for (QString& cell : cells) {
        cell.remove(cellSeparator);
        length += cell.size();
    }
    if (length > mostRoom) {
        tooLargeSpreadsheet();
    }
    const QString text = cells.join(cellSeparator);
    const size_t needed = size_t(row) + size_t(times);
    m_room += times * text.size();
    m_room += needed > rows.size() ? qint64(needed - rows.size()) * roomOfRow : 0;
    if (m_room > mostRoom) {
        tooLargeSpreadsheet();
    }
    if (needed > rows.size()) {
        rows.resize(needed);
    }
    std::fill_n(rows.begin() + row, times, TableRow{text, LineEnding::LineFeed, false});
}

} // namespace chrono_compare
