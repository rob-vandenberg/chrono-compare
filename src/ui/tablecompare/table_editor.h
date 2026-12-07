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

#include "folders/background_jobs.h"
#include "tablecompare/table_cursor.h"

// --- Version ------------------------------------------------------------
// table_editor.h 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Sort works out the new order on another thread
// v0.2.27: Initial release

namespace chrono_compare {

// What the person does to the tables; it works on the selection of the cursor.
class TableEditor : public QObject
{
    Q_OBJECT

public:
    TableEditor(TableDisplay& display, TableCursor& cursor, QObject* parent = nullptr);

    // The side of the cursor can be edited.
    bool canEdit() const;
    // There is a cell to change under the cursor.
    bool canModify() const;
    bool canCopyFrom(TableSide from) const;

    // False: the cell cannot hold it; the person was told.
    bool setCell(int row, int column, const QString& text);
    void clearCells();
    void cut();
    void copy() const;
    void paste();
    void copyRows(TableSide from);
    void copyCells(TableSide from);
    // The whole file of one side, as it is.
    bool copyFile(TableSide from);

    void deleteRows();
    void insertRow(bool after);
    bool canChangeColumns() const;
    void deleteColumns();
    void insertColumn(bool after);
    struct SortOrder
    {
        int column = 0; // on display
        bool descending = false;
    };
    // The selected rows, or all of them when less than two are selected. The order is worked out on another
    // thread, on copies, and taken as one edit when the tables are still the ones it was worked out from.
    void sort(const SortOrder& order);

    // The new text of cells of the side, as one step; by row of the file.
    using CellTexts = QMap<int, QList<std::pair<int, QString>>>;
    bool setCells(TableSide side, const CellTexts& texts);

signals:
    void message(const QString& text);

private:
    int sheetIndex(TableSide side) const;
    std::pair<int, int> selectedRows() const;
    std::pair<int, int> selectedColumns() const;
    int headerEnd(TableSide side) const;
    std::optional<TableRow> missingHeader(TableSide side) const;
    std::optional<TableRow> convertedRow(TableSide from, int sourceRow, int targetRow) const;
    void apply(TableSide side, TableEdit edit, QHash<int, int> partners = {});
    void tellRefused();

    TableDisplay& m_display;
    TableCursor& m_cursor;
    TableSession& m_session;
    folders::BackgroundJobs m_jobs{1};
};

} // namespace chrono_compare
