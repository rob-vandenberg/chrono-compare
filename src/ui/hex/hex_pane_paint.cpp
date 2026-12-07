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

#include "hex/hex_characters.h"
#include "hex/hex_pane.h"
#include "hex/hex_values.h"
#include "settings/program_scale.h"

#include <QPainter>
#include <QScrollBar>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_pane_paint.cpp 0.1.24

// --- Version history ----------------------------------------------------
// v0.1.24: Exact widths
// v0.1.23: Every size follows the scale
// v0.0.11: Initial release

namespace chrono_compare {

void HexPane::paintEvent(QPaintEvent*)
{
    QPainter painter(viewport());
    painter.setFont(scaledFont(m_options.font()));
    painter.fillRect(viewport()->rect(), m_colors.beyond);
    const int lines = viewport()->height() / m_metrics.lineHeight() + 1;
    for (int line = 0; line < lines && m_cursor.topRow() + line < m_cursor.rowCount(); ++line) {
        paintRow(painter, m_cursor.topRow() + line, line * m_metrics.lineHeight());
    }
    if (m_cursor.side() == m_side && hasFocus() && m_isCaretOn) {
        paintCaret(painter);
    }
    fetchShown();
}

void HexPane::paintRow(QPainter& painter, qint64 row, int y)
{
    const qint64 length = m_cursor.rowLength();
    const qint64 first = row * length;
    const qint64 last = std::min(first + length, m_session.visible().count());
    const std::vector<HexCell> cells =
        hexCells(m_session.alignment(), m_session.visible(), m_session.content(m_side), m_side, first, last);
    const int height = m_metrics.lineHeight();
    const int width = viewport()->width();
    const int addressWidth = m_metrics.addressWidth();
    painter.fillRect(0, y, width, height, m_colors.background);

    painter.save();
    painter.setClipRect(addressWidth, y, width - addressWidth, height);
    painter.translate(-horizontalScrollBar()->value(), 0);
    // The last row is as long as the others, beyond the end of both files.
    if (last == m_session.visible().count() && last < first + length) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QBrush(m_colors.endOfFile, Qt::DiagCrossPattern));
        const int hexStart = m_metrics.hexX(last - first);
        painter.drawRect(hexStart, y, m_metrics.hexX(length - 1) + m_metrics.hexWidth() - hexStart, height);
        painter.drawRect(m_metrics.textX(last - first), y,
                         m_metrics.textX(length) - m_metrics.textX(last - first), height);
    }
    for (size_t i = 0; i < cells.size(); ++i) {
        const qint64 visible = first + qint64(i);
        paintCell(painter, cells[i], visible, y, visible == m_cursor.position() && !m_cursor.hasSelection());
    }
    paintBreaks(painter, row, y, qint64(cells.size()));
    painter.restore();

    if (addressWidth > 0) {
        painter.fillRect(0, y, addressWidth - m_metrics.characterWidth() / 2, height, m_colors.addressBackground);
        const auto withByte = std::ranges::find_if(cells, [](const HexCell& cell) { return cell.offset >= 0; });
        if (withByte != cells.end()) {
            painter.setPen(m_colors.addressText);
            painter.drawText(m_metrics.characterWidth() / 4, y + m_metrics.baseline(),
                             hexAddress(withByte->offset, m_metrics.addressDigits()));
        }
    }
}

void HexPane::paintCell(QPainter& painter, const HexCell& cell, qint64 visible, int y, bool isCursor)
{
    const qint64 length = m_cursor.rowLength();
    const qint64 column = visible % length;
    const int height = m_metrics.lineHeight();
    const int character = m_metrics.characterWidth();
    // The colors run on between cells of one kind, as far as their group.
    const bool isLastOfRow = column + 1 == length;
    const int hexX = m_metrics.hexX(column);
    const int step = isLastOfRow ? m_metrics.hexWidth() : m_metrics.hexX(column + 1) - hexX;
    const QRect hexCell(hexX - (column == 0 ? 0 : character / 2), y, step, height);
    const QRect hexByte(hexX, y, m_metrics.hexWidth(), height);
    const QRect textCell(m_metrics.textX(column), y, m_metrics.textX(column + 1) - m_metrics.textX(column), height);
    const bool isSelected = m_cursor.side() == m_side && m_cursor.hasSelection()
        && visible >= m_cursor.selectionStart() && visible < m_cursor.selectionEnd();
    const bool differs = cell.kind != ByteRangeKind::Same && m_session.hasBothSides();

    if (isSelected) {
        painter.fillRect(hexCell, m_colors.selection);
        painter.fillRect(textCell, m_colors.selection);
    } else if (cell.offset >= 0 && differs) {
        painter.fillRect(hexCell, m_colors.differenceBackground);
        painter.fillRect(textCell, m_colors.differenceBackground);
    }
    if (cell.offset < 0) {
        const QBrush hatching(cell.isAfterEnd ? m_colors.endOfFile : m_colors.gap,
                              cell.isAfterEnd ? Qt::DiagCrossPattern : Qt::BDiagPattern);
        painter.fillRect(hexCell, hatching);
        painter.fillRect(textCell, hatching);
    }
    if (isCursor) {
        // The caret shows the column the person is in, the mark the same byte everywhere else.
        const bool hasCaret = m_cursor.side() == m_side && hasFocus();
        if (!hasCaret || m_cursor.column() != HexColumn::Hex) {
            painter.fillRect(hexByte, m_colors.cursor);
        }
        if (!hasCaret || m_cursor.column() != HexColumn::Text) {
            painter.fillRect(textCell, m_colors.cursor);
        }
    }
    if (cell.offset < 0) {
        return;
    }
    painter.setPen(differs ? m_colors.differenceText : m_colors.text);
    if (cell.isKnown) {
        static constexpr char digits[] = "0123456789ABCDEF";
        const QString hex = QString(QLatin1Char(digits[cell.byte >> 4])) + QLatin1Char(digits[cell.byte & 15]);
        painter.drawText(hexX, y + m_metrics.baseline(), hex);
        painter.drawText(textCell.left(), y + m_metrics.baseline(), QString(hexCharacter(cell.byte)));
    } else if (!m_session.content(m_side).isReadable(cell.offset)) {
        painter.drawText(hexX, y + m_metrics.baseline(), QStringLiteral("??"));
    }
}

// A line around the place where cells are left out.
void HexPane::paintBreaks(QPainter& painter, qint64 row, int y, qint64 cells)
{
    const qint64 length = m_cursor.rowLength();
    painter.setPen(m_colors.breakLine);
    for (qint64 column = 0; column < cells; ++column) {
        if (!m_session.visible().isBreak(row * length + column)) {
            continue;
        }
        const int bottom = y + m_metrics.lineHeight() - 1;
        const auto step = [&](int left, int x, int right) {
            painter.drawLine(x, y, right, y);
            if (column > 0) {
                painter.drawLine(x, y, x, bottom);
                painter.drawLine(left, bottom, x, bottom);
            }
        };
        const int half = m_metrics.characterWidth() / 2;
        step(m_metrics.hexX(0), m_metrics.hexX(column) - half, m_metrics.hexX(length - 1) + m_metrics.hexWidth());
        step(m_metrics.textX(0), m_metrics.textX(column), m_metrics.textX(length));
    }
}

void HexPane::paintCaret(QPainter& painter)
{
    const QPoint point = cursorPoint();
    if (point.x() < m_metrics.addressWidth()) {
        return;
    }
    const bool inHex = m_cursor.column() == HexColumn::Hex;
    const int width = m_cursor.isInserting() && !m_cursor.isSecondDigit() ? 2 : m_metrics.characterWidth();
    const int x = point.x() + (inHex && m_cursor.isSecondDigit() ? m_metrics.characterWidth() : 0);
    const bool isLine = m_cursor.isInserting() && !m_cursor.isSecondDigit();
    const int height = isLine ? m_metrics.lineHeight() : 3;
    painter.fillRect(x, point.y() + m_metrics.lineHeight() - height, width, height, m_colors.text);
}

QPoint HexPane::cursorPoint() const
{
    const qint64 length = m_cursor.rowLength();
    qint64 row = m_cursor.position() / length;
    qint64 column = m_cursor.position() % length;
    // Behind the last byte of a full last row there is no further row.
    if (column == 0 && row > 0 && row == m_cursor.rowCount()) {
        --row;
        column = length;
    }
    const bool inHex = m_cursor.column() == HexColumn::Hex;
    const int x = inHex ? m_metrics.hexX(column) : m_metrics.textX(column);
    return {x - horizontalScrollBar()->value() - 1, int(row - m_cursor.topRow()) * m_metrics.lineHeight()};
}

// Asks for what is shown and not in memory, and for a page around it.
void HexPane::fetchShown()
{
    const qint64 length = m_cursor.rowLength();
    const qint64 rows = viewport()->height() / m_metrics.lineHeight() + 1;
    const qint64 first = m_cursor.topRow() * length;
    const qint64 last = std::min(first + rows * length, m_session.visible().count());
    const std::vector<HexCell> cells =
        hexCells(m_session.alignment(), m_session.visible(), m_session.content(m_side), m_side, first, last);
    qint64 start = -1;
    qint64 end = -1;
    const auto flush = [&] {
        if (start >= 0) {
            m_session.fetch(m_side, start, end - start);
        }
        start = -1;
    };
    for (const HexCell& cell : cells) {
        if (cell.offset < 0 || cell.isKnown || !m_session.content(m_side).isReadable(cell.offset)) {
            continue;
        }
        if (start >= 0 && cell.offset != end) {
            flush();
        }
        start = start < 0 ? cell.offset : start;
        end = cell.offset + 1;
    }
    flush();
}

} // namespace chrono_compare
