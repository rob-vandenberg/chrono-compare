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

#include "tablecompare/table_cursor.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_cursor.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

TableCursor::TableCursor(TableDisplay& display, QObject* parent)
    : QObject(parent)
    , m_display(display)
{
    connect(&display, &TableDisplay::changed, this, &TableCursor::restore);
}

bool TableCursor::isValid() const
{
    return m_row >= 0 && m_row < m_display.rowCount() && m_column >= 0 && m_column < m_display.columnCount();
}

void TableCursor::remember()
{
    m_fileRow = m_display.fileRow(m_side, m_row);
    m_otherFileRow = m_display.fileRow(otherSide(m_side), m_row);
    m_sourceColumn = m_column < m_display.columnCount() ? m_display.sourceColumn(m_column) : 0;
}

// The same row of the file, wherever it stands now.
void TableCursor::restore()
{
    const int rows = m_display.rowCount();
    const int oldRow = m_row;
    const int oldColumn = m_column;
    if (m_display.sheet() != m_sheet) {
        m_sheet = m_display.sheet();
        m_row = 0;
        m_column = 0;
    } else if (rows > 0) {
        int found = m_fileRow >= 0 && m_display.fileRow(m_side, m_row) == m_fileRow ? m_row : -1;
        if (found < 0 && m_fileRow >= 0) {
            found = m_display.displayRowOf(m_side, m_fileRow);
        }
        if (found < 0 && m_otherFileRow >= 0) {
            found = m_display.displayRowOf(otherSide(m_side), m_otherFileRow);
        }
        m_row = std::clamp(found >= 0 ? found : m_row, 0, rows - 1);
        for (int i = 0; i < m_display.columnCount(); ++i) {
            if (m_display.sourceColumn(i) == m_sourceColumn) {
                m_column = i;
            }
        }
        m_column = std::clamp(m_column, 0, std::max(0, m_display.columnCount() - 1));
    }
    const bool rowsStayed = m_row == oldRow && m_column == oldColumn && std::max(m_row, m_anchorRow) < rows
        && m_anchorColumn < m_display.columnCount();
    if (!rowsStayed) {
        m_anchorRow = m_row;
        m_anchorColumn = m_column;
        m_selection = Selection::Cells;
    }
    if (rows > 0) {
        remember();
    }
    emit changed();
}

void TableCursor::moveTo(int row, int column, bool extend)
{
    select(m_side, row, column, extend ? m_selection : Selection::Cells, extend);
}

void TableCursor::setSide(TableSide side)
{
    if (side != m_side) {
        m_side = side;
        remember();
        emit changed();
    }
}

void TableCursor::select(TableSide side, int row, int column, Selection selection, bool extend)
{
    m_side = side;
    m_row = std::clamp(row, 0, std::max(0, m_display.rowCount() - 1));
    m_column = std::clamp(column, 0, std::max(0, m_display.columnCount() - 1));
    m_selection = selection;
    if (!extend) {
        m_anchorRow = m_row;
        m_anchorColumn = m_column;
    }
    remember();
    emit changed();
}

void TableCursor::selectRows(int first, int last)
{
    m_anchorRow = std::clamp(first, 0, std::max(0, m_display.rowCount() - 1));
    m_row = std::clamp(last, 0, std::max(0, m_display.rowCount() - 1));
    m_anchorColumn = m_column;
    m_selection = Selection::Rows;
    remember();
    emit changed();
}

void TableCursor::selectAll()
{
    selectRows(0, m_display.rowCount() - 1);
}

bool TableCursor::isSelected(int row, int column) const
{
    const bool inRows = row >= firstRow() && row <= lastRow();
    const bool inColumns = column >= firstColumn() && column <= lastColumn();
    switch (m_selection) {
    case Selection::Rows:
        return inRows;
    case Selection::Columns:
        return inColumns;
    case Selection::Cells:
        break;
    }
    return inRows && inColumns;
}

QString TableCursor::text() const
{
    return isValid() ? m_display.session().cell(m_side, m_display.sheet(), fileRow(),
                                                m_display.fileColumn(m_side, m_column))
                     : QString();
}

} // namespace chrono_compare
