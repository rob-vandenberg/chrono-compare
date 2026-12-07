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

#include "tablecompare/table_column_widths.h"
#include "tablecompare/table_editor.h"

#include <QAbstractScrollArea>

// --- Version ------------------------------------------------------------
// table_grid.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

class QLabel;

namespace chrono_compare {

class TableCellEdit;

// One side as a grid: the names of the columns, the numbers of the rows, and the cells.
class TableGrid : public QAbstractScrollArea
{
    Q_OBJECT

public:
    TableGrid(TableSide side, TableDisplay& display, TableCursor& cursor, TableEditor& editor,
              TableColumnWidths& widths, QWidget* parent = nullptr);

    void setLook(const TableLook& look);
    void setRowNumbers(bool shown);
    // Both scroll together.
    void linkTo(TableGrid& other);
    int rowsShown() const;
    int topRow() const;
    void setTopRow(int row);

    // Opens the editor of the cell the cursor is in, or closes it again.
    void toggleEdit();
    bool isEditing() const;
    // What is typed so far is taken over.
    void commitEdit();
    QRect cellPlace(int row, int column) const;
    QString statusText() const;

signals:
    void focused();
    void menuRequested(const QPoint& position);
    void rowClicked(int row); // for Align With
    void escaped();
    void scrolled();

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    int gutterWidth() const;
    int xOf(int column) const;
    int yOf(int row) const;
    int rowAt(int y) const;
    int columnAt(int x) const;
    // The column whose right edge is at this place of the header; -1: none.
    int edgeAt(const QPoint& point) const;
    bool moveCursor(QKeyEvent* event);
    void startEdit(const QString& text, bool selectAll);
    QRect editPlace() const;
    void followCursor();
    void updateScrollBars();
    void showStatus();
    void paintRow(QPainter& painter, int row);
    void paintGutter(QPainter& painter, int row);
    void paintHeader(QPainter& painter);
    void dragTo(const QPoint& point);

    const TableSide m_side;
    TableDisplay& m_display;
    TableCursor& m_cursor;
    TableEditor& m_editor;
    TableColumnWidths& m_widths;
    TableLook m_look;
    TableCellEdit* m_edit;
    QLabel* m_place;
    QLabel* m_editing;
    bool m_rowNumbers = true;
    enum class Drag { None, Cells, Rows, Columns, Edge };
    Drag m_drag = Drag::None;
    int m_dragColumn = -1;
    int m_dragStart = 0;
    // The cell that is edited, by its place in the file: other rows may come to be on display meanwhile.
    int m_editRow = -1;
    int m_editColumn = -1;
    double m_dragWidth = 0;
};

} // namespace chrono_compare
