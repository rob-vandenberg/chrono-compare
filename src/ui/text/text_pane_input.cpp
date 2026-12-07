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

#include "text/text_pane.h"
#include "text/text_pane_link.h"

#include <QApplication>
#include <QClipboard>
#include <QDropEvent>
#include <QHelpEvent>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QScrollBar>
#include <QToolTip>
#include <QWheelEvent>

// --- Version ------------------------------------------------------------
// text_pane_input.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

bool isTyping(const QKeyEvent& event)
{
    const QString text = event.text();
    if (text.isEmpty() || !(text.at(0).isPrint() || text.at(0).isSurrogate())) {
        return false;
    }
    // Ctrl+Alt is AltGr on some keyboards.
    const Qt::KeyboardModifiers modifiers = event.modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    return modifiers == Qt::NoModifier || modifiers == (Qt::ControlModifier | Qt::AltModifier);
}

// The keys that edit or move in any text editor, so that no menu takes them.
bool isEditorKey(const QKeyEvent& event)
{
    if (isTyping(event)) {
        return true;
    }
    switch (event.key()) {
    case Qt::Key_Backspace:
    case Qt::Key_Delete:
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Home:
    case Qt::Key_End:
    case Qt::Key_Insert:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
        return !event.modifiers().testFlag(Qt::AltModifier);
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        return !event.modifiers().testFlag(Qt::ControlModifier);
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
        return !event.modifiers().testFlag(Qt::AltModifier) || event.modifiers().testFlag(Qt::ShiftModifier);
    default:
        return false;
    }
}

} // namespace

bool TextPane::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride && isEditorKey(*static_cast<QKeyEvent*>(event))) {
        event->accept();
        return true;
    }
    return QAbstractScrollArea::event(event);
}

bool TextPane::viewportEvent(QEvent* event)
{
    if (event->type() == QEvent::ToolTip) {
        auto* help = static_cast<QHelpEvent*>(event);
        const int row = rowAt(help->pos().y());
        const int index = buttonAt(help->pos(), row);
        if (index >= 0) {
            QToolTip::showText(help->globalPos(), m_decorator->decoration(row).buttons.at(index).toolTip, this);
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QAbstractScrollArea::viewportEvent(event);
}

void TextPane::keyPressEvent(QKeyEvent* event)
{
    if (event->matches(QKeySequence::Undo)) {
        undo();
    } else if (event->matches(QKeySequence::Redo) || event->key() == Qt::Key_Redo) {
        redo();
    } else if (event->matches(QKeySequence::Cut)) {
        cut();
    } else if (event->matches(QKeySequence::Copy)) {
        copy();
    } else if (event->matches(QKeySequence::Paste)) {
        paste();
    } else if (event->matches(QKeySequence::SelectAll)) {
        selectAll();
    } else if (moveByKey(event)) {
        // moved
    } else if (isTyping(*event)) {
        typeText(event->text());
    } else {
        const bool control = event->modifiers().testFlag(Qt::ControlModifier);
        const bool shift = event->modifiers().testFlag(Qt::ShiftModifier);
        const bool alt = event->modifiers().testFlag(Qt::AltModifier);
        switch (event->key()) {
        case Qt::Key_Backspace:
            if (alt) {
                shift ? redo() : undo();
            } else {
                control ? deleteToStartOfWord() : backspace();
            }
            break;
        case Qt::Key_Delete:
            control ? deleteToEndOfWord() : deleteForwards();
            break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            newLine();
            break;
        case Qt::Key_Tab:
            tabulator();
            break;
        case Qt::Key_Backtab:
            decreaseIndent();
            break;
        case Qt::Key_Insert:
            if (control || shift || alt) {
                event->ignore();
                return;
            }
            setOverwriting(!m_overwriting);
            break;
        default:
            event->ignore();
            return;
        }
    }
    event->accept();
}

bool TextPane::focusNextPrevChild(bool)
{
    return false; // Tab is a character here
}

void TextPane::mousePressEvent(QMouseEvent* event)
{
    const QPoint point = event->position().toPoint();
    const PanePlace place = placeAt(point);
    const bool hasRow = place.row < m_rows->rowCount() && screenLineAt(point.y()) < heights().total();
    if (event->button() == Qt::MiddleButton) {
        // The selection of the window system is put where the person clicks.
        const QMimeData* data = QApplication::clipboard()->mimeData(QClipboard::Selection);
        if (data && !m_readOnly && QApplication::clipboard()->supportsSelection()) {
            setCaretRow(place.row, place.column);
            pasteFrom(*data);
        }
        return;
    }
    if (event->button() == Qt::RightButton) {
        if (!isInSelection(positionOf(place.row, place.column)) && !m_block) {
            setCaretRow(place.row, place.column);
        }
        return;
    }
    if (event->button() != Qt::LeftButton) {
        return;
    }
    m_pressed = point;
    const bool select = event->modifiers().testFlag(Qt::ShiftModifier);
    if (hasRow && m_rows->row(place.row).kind == TextRow::Kind::Collapsed) {
        if (collapseBox(yOfScreenLine(screenLineAt(point.y()))).adjusted(-2, -2, 2, 2).contains(point)) {
            emit collapsedRowClicked(place.row);
        }
        return;
    }
    if (hasRow) {
        const int button = buttonAt(point, place.row);
        if (button >= 0) {
            const int id = m_decorator->decoration(place.row).buttons.at(button).id;
            setCaretRow(place.row, 0);
            emit gutterButtonClicked(place.row, id);
            return;
        }
    }
    if (event->modifiers().testFlag(Qt::AltModifier)) {
        const int column = displayColumnAt(point);
        m_selecting = m_selectingBlock = true;
        if (select && m_block) {
            setBlockSelection({m_block->anchorRow, m_block->anchorColumn, place.row, column});
        } else {
            setBlockSelection({place.row, column, place.row, column});
        }
        return;
    }
    m_selecting = true;
    m_selectingBlock = false;
    if (gutterRectangle().contains(point) && hasRow) {
        m_selectUnit = SelectUnit::Line;
        m_unitStart = unitAround(positionOf(place.row, 0), SelectUnit::Line);
        if (m_rows->row(place.row).hasLine()) {
            setSelection({m_unitStart.start, m_unitStart.end});
        }
        return;
    }
    if (m_sinceDoubleClick.isValid() && m_sinceDoubleClick.elapsed() < QApplication::doubleClickInterval()
        && (point - m_doubleClicked).manhattanLength() < QApplication::startDragDistance()) {
        // The third click selects the line.
        m_sinceDoubleClick.invalidate();
        m_selectUnit = SelectUnit::Line;
        m_unitStart = unitAround(positionOf(place.row, 0), SelectUnit::Line);
        setSelection({m_unitStart.start, m_unitStart.end});
        return;
    }
    m_selectUnit = SelectUnit::Character;
    if (!select && hasSelection() && !m_block && isInSelection(positionOf(place.row, place.column))) {
        // A drag of the selected text, unless the button is let go first.
        m_mayDrag = true;
        m_selecting = false;
        return;
    }
    setCaretRow(place.row, place.column, select);
}

void TextPane::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint point = event->position().toPoint();
    if (m_mayDrag) {
        if ((point - m_pressed).manhattanLength() >= QApplication::startDragDistance()) {
            m_mayDrag = false;
            startDrag();
        }
        return;
    }
    if (m_selecting && event->buttons().testFlag(Qt::LeftButton)) {
        if (viewport()->rect().contains(point)) {
            m_scrollTimer.stop();
        } else if (!m_scrollTimer.isActive()) {
            m_scrollTimer.start();
        }
        const PanePlace place = placeAt(point);
        if (m_selectingBlock) {
            setBlockSelection({m_block ? m_block->anchorRow : place.row, m_block ? m_block->anchorColumn : 0,
                               place.row, displayColumnAt(point)});
        } else {
            selectTo(place);
        }
        return;
    }
    const int row = rowAt(point.y());
    const bool onCollapsed = row < m_rows->rowCount() && m_rows->row(row).kind == TextRow::Kind::Collapsed;
    if (gutterRectangle().contains(point) || onCollapsed) {
        viewport()->setCursor(buttonAt(point, row) >= 0 || onCollapsed ? Qt::PointingHandCursor : Qt::ArrowCursor);
    } else {
        viewport()->setCursor(isInSelection(positionAt(point)) ? Qt::ArrowCursor : Qt::IBeamCursor);
    }
}

void TextPane::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        return;
    }
    m_scrollTimer.stop();
    if (m_mayDrag) {
        m_mayDrag = false;
        const PanePlace place = placeAt(event->position().toPoint());
        setCaretRow(place.row, place.column);
    }
    if (m_selecting && hasSelection() && QApplication::clipboard()->supportsSelection()) {
        QApplication::clipboard()->setMimeData(selectedMimeData().release(), QClipboard::Selection);
    }
    m_selecting = m_selectingBlock = false;
}

void TextPane::mouseDoubleClickEvent(QMouseEvent* event)
{
    const QPoint point = event->position().toPoint();
    if (event->button() != Qt::LeftButton || gutterRectangle().contains(point)) {
        mousePressEvent(event);
        return;
    }
    const PanePlace place = placeAt(point);
    if (place.row >= m_rows->rowCount() || !m_rows->row(place.row).hasLine()) {
        return;
    }
    m_mayDrag = false;
    m_selecting = true;
    m_doubleClicked = point;
    m_sinceDoubleClick.start();
    m_selectUnit = SelectUnit::Word;
    m_unitStart = unitAround(positionOf(place.row, place.column), SelectUnit::Word);
    setSelection({m_unitStart.start, m_unitStart.end});
}

void TextPane::wheelEvent(QWheelEvent* event)
{
    if (event->modifiers().testFlag(Qt::ControlModifier)) {
        if (event->angleDelta().y() != 0) {
            event->angleDelta().y() > 0 ? zoomIn() : zoomOut();
        }
        event->accept();
        return;
    }
    if (m_settings.singleLine) {
        event->ignore();
        return;
    }
    QAbstractScrollArea::wheelEvent(event);
}

void TextPane::contextMenuEvent(QContextMenuEvent* event)
{
    const QPoint place = event->reason() == QContextMenuEvent::Keyboard
                             ? viewport()->mapToGlobal(caretRectangle().bottomLeft())
                             : event->globalPos();
    emit contextMenuRequested(place);
    event->accept();
}

void TextPane::focusInEvent(QFocusEvent* event)
{
    QAbstractScrollArea::focusInEvent(event);
    restartBlink();
    emit activated();
}

void TextPane::focusOutEvent(QFocusEvent* event)
{
    QAbstractScrollArea::focusOutEvent(event);
    restartBlink();
    m_preedit.clear();
}

void TextPane::dragEnterEvent(QDragEnterEvent* event)
{
    // Files are for the view around this pane.
    if (!m_readOnly && event->mimeData()->hasText() && !event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void TextPane::dragMoveEvent(QDragMoveEvent* event)
{
    const QPoint point = event->position().toPoint();
    if (m_readOnly || event->mimeData()->hasUrls()) {
        event->ignore();
        return;
    }
    m_dropPlace = positionAt(point);
    const int line = m_metrics->lineHeight();
    if (point.y() < line) {
        verticalScrollBar()->setValue(verticalScrollBar()->value() - 1);
    } else if (point.y() > viewport()->height() - line) {
        verticalScrollBar()->setValue(verticalScrollBar()->value() + 1);
    }
    viewport()->update();
    event->acceptProposedAction();
}

void TextPane::dragLeaveEvent(QDragLeaveEvent*)
{
    m_dropPlace.reset();
    viewport()->update();
}

void TextPane::dropEvent(QDropEvent* event)
{
    m_dropPlace.reset();
    if (m_readOnly || !event->mimeData()->hasText() || event->mimeData()->hasUrls()) {
        event->ignore();
        return;
    }
    const QString text = event->mimeData()->text();
    TextPosition place = positionAt(event->position().toPoint());
    const bool moveWithin = event->source() == this && event->dropAction() == Qt::MoveAction;
    if (moveWithin && isInSelection(place)) {
        event->setDropAction(Qt::IgnoreAction);
        event->accept();
        return;
    }
    edit(EditKind::Other, [&] {
        if (moveWithin) {
            const QList<TextRange> ranges = selectedRanges();
            const auto follow = connect(&m_document, &TextDocument::changed, this, [&place](const TextChange& change) {
                place = mapPosition(place, change);
            });
            for (auto range = ranges.rbegin(); range != ranges.rend(); ++range) {
                m_document.replace(*range, QString());
            }
            disconnect(follow);
        }
        m_block.reset();
        m_moreRanges.clear();
        m_gapRow = -1;
        m_anchor = place;
        const TextPosition start = place;
        const TextPosition end = m_document.replace({place, place}, text);
        m_anchor = start;
        m_caret = end;
    });
    event->acceptProposedAction();
    setFocus();
}

void TextPane::inputMethodEvent(QInputMethodEvent* event)
{
    m_preedit = event->preeditString();
    if (!event->commitString().isEmpty()) {
        typeText(event->commitString());
    }
    viewport()->update();
    event->accept();
}

QVariant TextPane::inputMethodQuery(Qt::InputMethodQuery query) const
{
    switch (query) {
    case Qt::ImEnabled:
        return !m_readOnly;
    case Qt::ImCursorRectangle:
        return caretRectangle().translated(viewport()->pos());
    case Qt::ImFont:
        return m_metrics->font();
    case Qt::ImCursorPosition:
        return m_caret.column;
    case Qt::ImSurroundingText:
        return m_document.line(m_caret.line);
    case Qt::ImCurrentSelection:
        return selectedText();
    default:
        return QAbstractScrollArea::inputMethodQuery(query);
    }
}

} // namespace chrono_compare
