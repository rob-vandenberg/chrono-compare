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

// --- Version ------------------------------------------------------------
// spreadsheet_tables.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

// Gathers the sheets of a spreadsheet, and stops where they would take too much room.
class SpreadsheetTables
{
public:
    static constexpr int mostRows = 1'048'576;
    static constexpr int mostColumns = 16'384;
    static constexpr size_t mostSheets = 10'000;

    void beginSheet(const QString& name);
    // Puts the row there, 0 being the first. Empty cells at its end are left out.
    void setRow(int row, QStringList cells, int times = 1);

    std::vector<TableSheet> take() { return std::move(m_sheets); }

private:
    std::vector<TableSheet> m_sheets;
    qint64 m_room = 0;
};

} // namespace chrono_compare
