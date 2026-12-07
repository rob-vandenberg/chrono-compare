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

#include "hex/hex_pane.h"

#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScrollBar>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_pane_input.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// Tab is a key of the pane itself, and what is typed is no shortcut.
bool HexPane::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (key->modifiers() == Qt::NoModifier || key->modifiers() == Qt::ShiftModifier) {
            if (!key->text().isEmpty() && key->text().at(0).isPrint()) {
                event->accept();
                return true;
            }
        }
    }
    if (event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) {
            keyPressEvent(key);
            return true;
        }
    }
    return QAbstractScrollArea::event(event);
}

bool HexPane::moveCursor(QKeyEvent* event)
{
    const bool select = event->modifiers() & Qt::ShiftModifier;
    const bool control = event->modifiers() & Qt::ControlModifier;
    if (event->modifiers() & (Qt::AltModifier | Qt::MetaModifier)) {
        return false;
    }
    const qint64 position = m_cursor.position();
    const qint64 length = m_cursor.rowLength();
    const qint64 page = std::max<qint64>(1, m_cursor.rowsShown() - 1);
    const qint64 rowStart = position - position % length;
    qint64 target = position;
    switch (event->key()) {
    case Qt::Key_Left:
        target = m_cursor.hasSelection() && !select ? m_cursor.selectionStart() : position - 1;
        break;
    case Qt::Key_Right:
        target = m_cursor.hasSelection() && !select ? m_cursor.selectionEnd() : position + 1;
        break;
    case Qt::Key_Up:
        if (control) {
            m_cursor.setTopRow(m_cursor.topRow() - 1);
            return true;
        }
        target = position >= length ? position - length : position;
        break;
    case Qt::Key_Down:
        if (control) {
            m_cursor.setTopRow(m_cursor.topRow() + 1);
            return true;
        }
        target = position + length;
        break;
    case Qt::Key_PageUp:
        target = position >= page * length ? position - page * length : position % length;
        m_cursor.setTopRow(m_cursor.topRow() - page);
        break;
    case Qt::Key_PageDown:
        target = position + page * length;
        m_cursor.setTopRow(m_cursor.topRow() + page);
        break;
    case Qt::Key_Home:
        target = control ? 0 : rowStart;
        break;
    case Qt::Key_End:
        target = control ? m_session.visible().count() : rowStart + length - 1;
        break;
    default:
        return false;
    }
    m_cursor.setPosition(target, select);
    return true;
}

void HexPane::keyPressEvent(QKeyEvent* event)
{
    const bool plain = !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
    if (moveCursor(event)) {
        return;
    }
    switch (plain ? event->key() : 0) {
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        m_cursor.setColumn(m_cursor.column() == HexColumn::Hex ? HexColumn::Text : HexColumn::Hex);
        followCursor();
        return;
    case Qt::Key_Insert:
        m_cursor.setInserting(!m_cursor.isInserting());
        return;
    case Qt::Key_Backspace:
        m_editor.backspace();
        return;
    case Qt::Key_Delete:
        m_editor.removeForward();
        return;
    default:
        break;
    }
    if (!plain || !m_editor.type(event->text())) {
        QAbstractScrollArea::keyPressEvent(event);
    }
}

qint64 HexPane::positionAt(const QPoint& point, HexColumn& column) const
{
    const int y = point.y();
    const qint64 line = y >= 0 ? y / m_metrics.lineHeight() : -1;
    const qint64 row = std::max<qint64>(0, m_cursor.topRow() + line);
    bool inText = false;
    const qint64 inRow = m_metrics.columnAt(point.x() + horizontalScrollBar()->value(), inText);
    column = inText ? HexColumn::Text : HexColumn::Hex;
    return std::min(row * m_cursor.rowLength() + inRow, m_session.visible().count());
}

void HexPane::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton) {
        return;
    }
    HexColumn column = HexColumn::Hex;
    const qint64 position = positionAt(event->position().toPoint(), column);
    const bool inSelection = m_cursor.side() == m_side && m_cursor.hasSelection()
        && position >= m_cursor.selectionStart() && position <= m_cursor.selectionEnd();
    if (event->button() == Qt::RightButton && inSelection) {
        return;
    }
    const bool select = event->button() == Qt::LeftButton && (event->modifiers() & Qt::ShiftModifier)
        && m_cursor.side() == m_side;
    m_cursor.setPlace(m_side, column, position, select);
    m_isDragging = event->button() == Qt::LeftButton;
}

void HexPane::dragTo(const QPoint& point)
{
    HexColumn column = HexColumn::Hex;
    const qint64 position = positionAt(point, column);
    m_cursor.setPosition(position, true);
}

void HexPane::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_isDragging) {
        return;
    }
    const QPoint point = event->position().toPoint();
    if (point.y() < 0 || point.y() >= viewport()->height()) {
        m_autoScroll.start(50, this);
    } else {
        m_autoScroll.stop();
        dragTo(point);
    }
}

void HexPane::mouseReleaseEvent(QMouseEvent*)
{
    m_isDragging = false;
    m_autoScroll.stop();
}

// Selects the difference, or the byte.
void HexPane::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        return;
    }
    HexColumn column = HexColumn::Hex;
    const qint64 position = positionAt(event->position().toPoint(), column);
    const HexAlignment::Run run = m_session.alignment().runAt(m_session.visible().toCell(position));
    const qint64 start = run.isEmpty() ? position : m_session.visible().fromCell(run.start);
    const qint64 end = run.isEmpty() ? position + 1 : m_session.visible().fromCell(run.end - 1) + 1;
    m_cursor.setPlace(m_side, column, start);
    m_cursor.setPosition(end, true);
}

void HexPane::timerEvent(QTimerEvent* event)
{
    if (event->timerId() == m_autoScroll.timerId()) {
        const QPoint point = viewport()->mapFromGlobal(QCursor::pos());
        m_cursor.setTopRow(m_cursor.topRow() + (point.y() < 0 ? -1 : 1));
        dragTo({point.x(), std::clamp(point.y(), 0, viewport()->height() - 1)});
    } else if (event->timerId() == m_blink.timerId()) {
        m_isCaretOn = !m_isCaretOn;
        viewport()->update();
    } else {
        QAbstractScrollArea::timerEvent(event);
    }
}

void HexPane::contextMenuEvent(QContextMenuEvent* event)
{
    const bool byKey = event->reason() == QContextMenuEvent::Keyboard;
    const QPoint below = cursorPoint() + QPoint(0, m_metrics.lineHeight());
    emit menuRequested(byKey ? viewport()->mapToGlobal(below) : event->globalPos());
}

} // namespace chrono_compare
