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

#include "tablecompare/table_display.h"

// --- Version ------------------------------------------------------------
// table_cursor.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// Where the person is in the tables, and what is selected; the panes share it.
class TableCursor : public QObject
{
    Q_OBJECT

public:
    enum class Selection { Cells, Rows, Columns };

    explicit TableCursor(TableDisplay& display, QObject* parent = nullptr);

    TableSide side() const { return m_side; }
    int row() const { return m_row; }
    int column() const { return m_column; }
    // Keeps the selection going on when `extend`.
    void moveTo(int row, int column, bool extend = false);
    void setSide(TableSide side);
    void select(TableSide side, int row, int column, Selection selection, bool extend = false);
    void selectRows(int first, int last);
    void selectAll();

    Selection selection() const { return m_selection; }
    bool hasSelection() const { return m_selection != Selection::Cells || m_row != m_anchorRow || m_column != m_anchorColumn; }
    int firstRow() const { return std::min(m_row, m_anchorRow); }
    int lastRow() const { return std::max(m_row, m_anchorRow); }
    int firstColumn() const { return std::min(m_column, m_anchorColumn); }
    int lastColumn() const { return std::max(m_column, m_anchorColumn); }
    bool isSelected(int row, int column) const;
    bool isValid() const;
    // The row of the file the cursor is in; -1: a gap.
    int fileRow() const { return m_display.fileRow(m_side, m_row); }
    QString text() const;

signals:
    void changed();

private:
    void remember();
    void restore();

    TableDisplay& m_display;
    TableSide m_side = TableSide::Left;
    int m_row = 0;
    int m_column = 0;
    int m_anchorRow = 0;
    int m_anchorColumn = 0;
    Selection m_selection = Selection::Cells;
    int m_sheet = 0;
    // The places in the files, to come back to when other rows are on display.
    int m_fileRow = -1;
    int m_otherFileRow = -1;
    int m_sourceColumn = 0;
};

} // namespace chrono_compare
