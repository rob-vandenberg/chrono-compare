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

#include "hex/hex_cells.h"
#include "hex/hex_colors.h"
#include "hex/hex_editor.h"
#include "hex/hex_metrics.h"

#include <QAbstractScrollArea>
#include <QBasicTimer>

// --- Version ------------------------------------------------------------
// hex_pane.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

class QLabel;

namespace chrono_compare {

// The bytes of one side.
class HexPane : public QAbstractScrollArea
{
    Q_OBJECT

public:
    HexPane(HexSide side, HexSession& session, HexCursor& cursor, HexEditor& editor, QWidget* parent = nullptr);

    HexSide side() const { return m_side; }
    void setOptions(const HexViewOptions& options);
    // The bytes that fit next to each other.
    qint64 fittingRowLength() const;
    QPoint cursorPoint() const;

signals:
    void resized();
    void focused();
    void pathsDropped(const QStringList& paths);
    void menuRequested(const QPoint& globalPosition);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;
    void changeEvent(QEvent* event) override;
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void timerEvent(QTimerEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    qint64 largestSize() const;
    void updateScrollBars();
    void updateCorner();
    void followCursor();
    void paintRow(QPainter& painter, qint64 row, int y);
    void paintCell(QPainter& painter, const HexCell& cell, qint64 visible, int y, bool isCursor);
    void paintBreaks(QPainter& painter, qint64 row, int y, qint64 cells);
    void paintCaret(QPainter& painter);
    void fetchShown();
    qint64 positionAt(const QPoint& point, HexColumn& column) const;
    bool moveCursor(QKeyEvent* event);
    void dragTo(const QPoint& point);

    const HexSide m_side;
    HexSession& m_session;
    HexCursor& m_cursor;
    HexEditor& m_editor;
    HexViewOptions m_options;
    HexMetrics m_metrics;
    HexColors m_colors;
    QLabel* m_corner;
    QLabel* m_selectionCorner;
    qint64 m_rowsPerStep = 1; // of the scroll bar: more rows than it has values
    bool m_isScrolling = false;
    bool m_isDragging = false;
    bool m_isCaretOn = true;
    QBasicTimer m_blink;
    QBasicTimer m_autoScroll;
};

} // namespace chrono_compare
