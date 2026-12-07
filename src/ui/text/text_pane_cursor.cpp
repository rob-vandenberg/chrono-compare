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
#include "textdocument/line_columns.h"

#include <QKeyEvent>
#include <QScrollBar>

// --- Version ------------------------------------------------------------
// text_pane_cursor.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

int TextPane::caretRow() const
{
    const int last = std::max(0, m_rows->rowCount() - 1);
    return std::clamp(m_gapRow >= 0 ? m_gapRow : m_rows->rowOfLine(m_caret.line), 0, last);
}

int TextPane::caretDisplayColumn() const
{
    return displayColumn(m_document.line(m_caret.line), m_caret.column, std::max(1, m_settings.tabStop));
}

TextPosition TextPane::positionInGap(int row) const
{
    for (int below = row + 1; below < m_rows->rowCount(); ++below) {
        const TextRow found = m_rows->row(below);
        if (found.line >= 0) {
            return m_document.clamped({found.line, 0});
        }
    }
    return m_document.end();
}

TextPosition TextPane::positionOf(int row, int column) const
{
    if (row >= m_rows->rowCount()) {
        return m_document.end();
    }
    const TextRow found = m_rows->row(row);
    return found.hasLine() ? m_document.clamped({found.line, column}) : positionInGap(row);
}

void TextPane::placeCaret(TextPosition position, int gapRow, bool select, bool keepX)
{
    const bool hadSelection = hasSelection();
    m_caret = m_document.clamped(position);
    m_gapRow = gapRow;
    m_block.reset();
    m_moreRanges.clear();
    if (!select) {
        m_anchor = m_caret;
    }
    if (!keepX) {
        m_wantedX = -1;
    }
    caretChanged(hadSelection);
}

void TextPane::caretChanged(bool selectionWasThere)
{
    if (m_editing == 0) {
        m_document.closeUndoStep();
    }
    restartBlink();
    if (!m_link || !m_link->isFollowing()) {
        ensureCaretVisible();
    }
    viewport()->update();
    updateMicroFocus();
    emit caretMoved();
    if (selectionWasThere || hasSelection()) {
        emit selectionChanged();
    }
}

void TextPane::setCaret(TextPosition position, bool select)
{
    placeCaret(position, -1, select, false);
}

void TextPane::setCaretRow(int row, int column, bool select)
{
    if (row < 0 || row >= m_rows->rowCount()) {
        return;
    }
    const bool hasLine = m_rows->row(row).hasLine();
    placeCaret(positionOf(row, column), hasLine ? -1 : row, select, false);
}

void TextPane::setSelection(const TextSelection& selection)
{
    m_anchor = m_document.clamped(selection.anchor);
    placeCaret(selection.caret, -1, true, false);
}

void TextPane::setSelectedRanges(const QList<TextRange>& ranges)
{
    if (ranges.isEmpty()) {
        return;
    }
    m_anchor = m_document.clamped(ranges.last().start);
    placeCaret(ranges.last().end, -1, true, false);
    m_moreRanges = ranges;
    m_moreRanges.removeLast();
    viewport()->update();
    emit selectionChanged();
}

void TextPane::selectRows(int firstRow, int lastRow)
{
    const TextPosition start = positionOf(firstRow, 0);
    const TextPosition end = lastRow + 1 < m_rows->rowCount() ? positionOf(lastRow + 1, 0) : m_document.end();
    setSelection({start, end});
}

void TextPane::setBlockSelection(const BlockSelection& block)
{
    const bool hadSelection = hasSelection();
    const int row = std::clamp(block.caretRow, 0, std::max(0, m_rows->rowCount() - 1));
    m_block = block;
    m_block->caretRow = row;
    m_moreRanges.clear();
    m_gapRow = -1;
    if (row < m_rows->rowCount()) {
        const TextRow found = m_rows->row(row);
        if (found.hasLine()) {
            const int column = columnAtDisplay(m_document.line(found.line), block.caretColumn, m_settings.tabStop);
            m_caret = m_document.clamped({found.line, column});
        } else {
            m_gapRow = row;
            m_caret = positionInGap(row);
        }
    }
    m_anchor = m_caret;
    caretChanged(hadSelection);
}

bool TextPane::hasSelection() const
{
    if (m_block) {
        return m_block->anchorRow != m_block->caretRow || m_block->anchorColumn != m_block->caretColumn;
    }
    return m_anchor != m_caret || !m_moreRanges.isEmpty();
}

QList<TextRange> TextPane::blockRanges() const
{
    QList<TextRange> ranges;
    const auto [firstRow, lastRow] = std::minmax(m_block->anchorRow, m_block->caretRow);
    const auto [left, right] = std::minmax(m_block->anchorColumn, m_block->caretColumn);
    for (int row = firstRow; row <= lastRow && row < m_rows->rowCount(); ++row) {
        const TextRow found = m_rows->row(row);
        if (found.hasLine()) {
            const QString& line = m_document.line(found.line);
            ranges.append(TextRange{{found.line, columnAtDisplay(line, left, m_settings.tabStop)},
                           {found.line, columnAtDisplay(line, right, m_settings.tabStop)}});
        }
    }
    return ranges;
}

QList<TextRange> TextPane::shownPartsOf(const TextRange& range) const
{
    if (!m_rows->hidesLines() || range.isEmpty()) {
        return {range};
    }
    QList<TextRange> parts;
    for (int line = range.start.line; line <= range.end.line; ++line) {
        if (!m_rows->isLineShown(line)) {
            continue;
        }
        const int from = line == range.start.line ? range.start.column : 0;
        const TextPosition end = line == range.end.line ? range.end : m_document.clamped({line + 1, 0});
        if (!parts.isEmpty() && parts.last().end == TextPosition{line, from}) {
            parts.last().end = end;
        } else if (TextPosition{line, from} != end) {
            parts.append(TextRange{{line, from}, end});
        }
    }
    return parts;
}

QList<TextRange> TextPane::selectedRanges() const
{
    if (m_block) {
        return blockRanges();
    }
    QList<TextRange> ranges;
    for (const TextRange& range : m_moreRanges) {
        ranges += shownPartsOf(range);
    }
    if (m_anchor != m_caret) {
        ranges += shownPartsOf(selection().range());
    }
    std::sort(ranges.begin(), ranges.end(),
              [](const TextRange& a, const TextRange& b) { return a.start < b.start; });
    return ranges;
}

QString TextPane::selectedText() const
{
    QString text;
    bool first = true;
    for (const TextRange& range : selectedRanges()) {
        if (!first && (m_block || !text.endsWith(QLatin1Char('\n')))) {
            text += QLatin1Char('\n');
        }
        text += m_document.text(range);
        first = false;
    }
    return text;
}

std::pair<int, int> TextPane::selectedLines() const
{
    const QList<TextRange> ranges = selectedRanges();
    if (ranges.isEmpty()) {
        return {m_caret.line, m_caret.line};
    }
    const TextPosition end = ranges.last().end;
    // A selection that ends before a line does not touch it.
    const bool endsBefore = end.column == 0 && end.line > ranges.last().start.line;
    return {ranges.first().start.line, endsBefore ? end.line - 1 : end.line};
}

bool TextPane::isInSelection(TextPosition position) const
{
    const QList<TextRange> ranges = selectedRanges();
    return std::any_of(ranges.begin(), ranges.end(), [&](const TextRange& range) {
        return position >= range.start && position < range.end;
    });
}

void TextPane::moveHorizontally(bool forward, bool byWord, bool select)
{
    if (hasSelection() && !select && !byWord && !m_block) {
        const TextRange range = selection().range();
        setCaret(forward ? range.end : range.start);
        return;
    }
    const QString& line = m_document.line(m_caret.line);
    if (m_gapRow >= 0) {
        moveVertically(forward ? 1 : -1, select);
        return;
    }
    if (forward) {
        if (m_caret.column < line.size()) {
            const int column = byWord ? nextWordStart(line, m_caret.column) : nextCharacter(line, m_caret.column);
            setCaret({m_caret.line, column}, select);
            return;
        }
    } else if (m_caret.column > 0) {
        const int column = byWord ? previousWordStart(line, m_caret.column) : previousCharacter(line, m_caret.column);
        setCaret({m_caret.line, column}, select);
        return;
    }
    // On to the nearest shown line.
    const int step = forward ? 1 : -1;
    for (int next = m_caret.line + step; next >= 0 && next < m_document.lineCount(); next += step) {
        if (m_rows->isLineShown(next)) {
            setCaret({next, forward ? 0 : m_document.lineLength(next)}, select);
            return;
        }
    }
    if (!select) {
        setCaret(m_caret);
    }
}

void TextPane::moveVertically(int screenLines, bool select)
{
    if (m_rows->rowCount() == 0) {
        return;
    }
    const PanePlace from = caretPlace();
    if (m_wantedX < 0) {
        m_wantedX = xInRow(from);
    }
    const int step = screenLines < 0 ? -1 : 1;
    const int last = heights().total() - 1;
    int target = std::clamp(heights().startOfRow(from.row) + from.part + screenLines, 0, last);
    RowHeights::Place place = heights().placeAt(target);
    while (m_rows->row(place.row).kind == TextRow::Kind::Collapsed) {
        target += step;
        if (target < 0 || target > last) {
            return;
        }
        place = heights().placeAt(target);
    }
    const TextRow row = m_rows->row(place.row);
    if (!row.hasLine()) {
        placeCaret(positionInGap(place.row), place.row, select, true);
        return;
    }
    const LineLayout& layout = layoutOf(row.line);
    const int part = std::min(place.part, layout.partCount() - 1);
    placeCaret({row.line, layout.columnAt(part, m_wantedX)}, -1, select, true);
}

void TextPane::moveToLineEnd(bool end, bool select)
{
    if (m_gapRow >= 0) {
        return;
    }
    const LineLayout& layout = layoutOf(m_caret.line);
    const int part = layout.partOf(m_caret.column);
    const int last = layout.partEnd(part);
    // The end of a wrapped part is the place before its last character.
    const int partEnd = part + 1 < layout.partCount() ? previousCharacter(m_document.line(m_caret.line), last) : last;
    setCaret({m_caret.line, end ? partEnd : layout.partStart(part)}, select);
}

void TextPane::extendBlock(int rows, int columns)
{
    BlockSelection block;
    if (m_block) {
        block = *m_block;
    } else {
        block = {caretRow(), caretDisplayColumn(), caretRow(), caretDisplayColumn()};
    }
    block.caretRow = std::clamp(block.caretRow + rows, 0, std::max(0, m_rows->rowCount() - 1));
    block.caretColumn = std::max(0, block.caretColumn + columns);
    setBlockSelection(block);
}

TextRange TextPane::unitAround(TextPosition position, SelectUnit unit) const
{
    const QString& line = m_document.line(position.line);
    switch (unit) {
    case SelectUnit::Character:
        break;
    case SelectUnit::Word: {
        const bool atEnd = position.column >= line.size();
        const int column = atEnd ? previousCharacter(line, position.column) : position.column;
        return {{position.line, wordStart(line, column)}, {position.line, wordEnd(line, column)}};
    }
    case SelectUnit::Line:
        if (position.line + 1 < m_document.lineCount()) {
            return {{position.line, 0}, {position.line + 1, 0}};
        }
        return {{position.line, 0}, {position.line, int(line.size())}};
    }
    return {position, position};
}

void TextPane::selectTo(const PanePlace& place)
{
    const TextPosition position = positionOf(place.row, place.column);
    const bool isGap = place.row < m_rows->rowCount() && !m_rows->row(place.row).hasLine();
    if (m_selectUnit == SelectUnit::Character) {
        placeCaret(position, isGap ? place.row : -1, true, false);
        return;
    }
    const TextRange unit = unitAround(position, m_selectUnit);
    if (position < m_unitStart.start) {
        setSelection({m_unitStart.end, unit.start});
    } else {
        setSelection({m_unitStart.start, std::max(unit.end, m_unitStart.end)});
    }
}

bool TextPane::moveByKey(QKeyEvent* event)
{
    const bool select = event->modifiers().testFlag(Qt::ShiftModifier);
    const bool control = event->modifiers().testFlag(Qt::ControlModifier);
    const bool alt = event->modifiers().testFlag(Qt::AltModifier);
    const int key = event->key();
    const int page = std::max(1, viewport()->height() / m_metrics->lineHeight() - 1);
    if (alt && select) {
        switch (key) {
        case Qt::Key_Left:
            extendBlock(0, -1);
            return true;
        case Qt::Key_Right:
            extendBlock(0, 1);
            return true;
        case Qt::Key_Up:
            extendBlock(-1, 0);
            return true;
        case Qt::Key_Down:
            extendBlock(1, 0);
            return true;
        case Qt::Key_PageUp:
            extendBlock(-page, 0);
            return true;
        case Qt::Key_PageDown:
            extendBlock(page, 0);
            return true;
        default:
            return false;
        }
    }
    if (alt) {
        return false;
    }
    switch (key) {
    case Qt::Key_Left:
        moveHorizontally(false, control, select);
        return true;
    case Qt::Key_Right:
        moveHorizontally(true, control, select);
        return true;
    case Qt::Key_Up:
    case Qt::Key_Down: {
        const int step = key == Qt::Key_Up ? -1 : 1;
        if (m_settings.singleLine) {
            emit leaveLineRequested(step);
        } else if (control) {
            verticalScrollBar()->setValue(verticalScrollBar()->value() + step);
        } else {
            moveVertically(step, select);
        }
        return true;
    }
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
        if (m_settings.singleLine) {
            return false;
        }
        if (control) {
            // To the top or the bottom of what is on the screen.
            const int edge = topLine() + (key == Qt::Key_PageUp ? 0 : page);
            const PanePlace place = caretPlace();
            moveVertically(edge - heights().startOfRow(place.row) - place.part, select);
        } else {
            const int step = key == Qt::Key_PageUp ? -page : page;
            verticalScrollBar()->setValue(verticalScrollBar()->value() + step);
            moveVertically(step, select);
        }
        return true;
    case Qt::Key_Home:
    case Qt::Key_End:
        if (control) {
            const bool end = key == Qt::Key_End;
            const int row = end ? m_rows->rowCount() - 1 : 0;
            if (m_rows->rowCount() > 0) {
                const TextRow found = m_rows->row(row);
                setCaret(end && found.hasLine() ? TextPosition{found.line, m_document.lineLength(found.line)}
                                                : positionOf(row, 0),
                         select);
            }
        } else {
            moveToLineEnd(key == Qt::Key_End, select);
        }
        return true;
    default:
        return false;
    }
}

} // namespace chrono_compare
