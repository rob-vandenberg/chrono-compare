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
#include "settings/program_scale.h"
#include "text/text_pane_link.h"
#include "textdocument/line_columns.h"

#include <QScrollBar>
#include <QtMath>

// --- Version ------------------------------------------------------------
// text_pane_geometry.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.16: Lines shown with numbers of their own
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

constexpr int buttonWidth = 16;
constexpr int bookmarkWidth = 16;
constexpr int textMargin = 2;
constexpr int collapseBoxSize = 9;

} // namespace

LineLayout& TextPane::layoutOf(int line) const
{
    if (LineLayout* known = m_layouts.object(line)) {
        return *known;
    }
    auto* layout = new LineLayout(m_document.line(line), *m_metrics, wrapWidth());
    m_layouts.insert(line, layout);
    return *layout;
}

qreal TextPane::wrapWidth() const
{
    return m_settings.wordWrap ? std::max(1, textRectangle().width() - 2 * scaledSize(textMargin)) : 0;
}

void TextPane::forgetMeasures()
{
    m_layouts.clear();
    m_partsPerLine.clear();
    m_heightsKnown = false;
    m_measured = false;
    if (m_link) {
        m_link->forgetHeights();
    }
}

std::vector<int> TextPane::partsPerRow() const
{
    const qreal width = wrapWidth();
    if (m_partsPerLine.empty()) {
        m_partsPerLine.reserve(size_t(m_document.lineCount()));
        for (int line = 0; line < m_document.lineCount(); ++line) {
            m_partsPerLine.push_back(int(LineLayout::partStarts(m_document.line(line), *m_metrics, width).size()));
        }
    }
    std::vector<int> parts(size_t(m_rows->rowCount()), 1);
    for (size_t row = 0; row < parts.size(); ++row) {
        const TextRow textRow = m_rows->row(int(row));
        if (textRow.kind == TextRow::Kind::Line) {
            parts[row] = m_partsPerLine[size_t(textRow.line)];
        }
    }
    return parts;
}

const RowHeights& TextPane::heights() const
{
    if (m_link) {
        return m_link->heights();
    }
    if (!m_heightsKnown) {
        m_heightsKnown = true;
        if (m_settings.wordWrap) {
            m_ownHeights.setParts(partsPerRow());
        } else {
            m_ownHeights.setUniform(m_rows->rowCount());
        }
    }
    return m_ownHeights;
}

qreal TextPane::widthOfLine(int line) const
{
    const QString& text = m_document.line(line);
    qreal x = 0;
    for (const QChar character : text) {
        x = m_metrics->advanced(x, character.unicode());
    }
    return x;
}

void TextPane::measureLines() const
{
    if (m_measured) {
        return;
    }
    m_measured = true;
    m_widest = 0;
    for (int line = 0; line < m_document.lineCount(); ++line) {
        const QString& text = m_document.line(line);
        // Only a line that can be the widest is measured.
        const qreal most = qreal(text.size() + text.count(QLatin1Char('\t')) * m_settings.tabStop)
                           * m_metrics->spaceWidth() * 2;
        if (most > m_widest) {
            m_widest = std::max(m_widest, widthOfLine(line));
        }
    }
}

void TextPane::followMeasures(const TextChange& change)
{
    m_layouts.clear();
    m_heightsKnown = false;
    if (m_link) {
        m_link->forgetHeights();
    }
    const int first = change.firstLine();
    const int removed = change.removedLines();
    const int inserted = change.insertedLines();
    if (m_measured) {
        for (int line = first; line < first + inserted; ++line) {
            m_widest = std::max(m_widest, widthOfLine(line));
        }
    }
    if (m_partsPerLine.empty()) {
        return;
    }
    std::vector<int> parts;
    parts.reserve(size_t(inserted));
    for (int line = first; line < first + inserted; ++line) {
        parts.push_back(int(LineLayout::partStarts(m_document.line(line), *m_metrics, wrapWidth()).size()));
    }
    const auto at = m_partsPerLine.begin() + first;
    m_partsPerLine.insert(m_partsPerLine.erase(at, at + removed), parts.begin(), parts.end());
}

void TextPane::updateScrollBars()
{
    const int total = heights().total();
    const int page = std::max(1, viewport()->height() / m_metrics->lineHeight());
    verticalScrollBar()->setPageStep(page);
    verticalScrollBar()->setSingleStep(1);
    verticalScrollBar()->setRange(0, m_settings.singleLine ? 0 : std::max(0, total - page));
    const int width = textRectangle().width();
    if (m_settings.wordWrap) {
        horizontalScrollBar()->setRange(0, 0);
        return;
    }
    measureLines();
    const int space = qCeil(m_metrics->spaceWidth());
    horizontalScrollBar()->setPageStep(std::max(1, width));
    horizontalScrollBar()->setSingleStep(space * 2);
    // A linked pane scrolls as far as its neighbours; room is left for the caret.
    int widest = qCeil(m_widest);
    if (m_link) {
        widest = qCeil(m_link->widestLine());
    }
    horizontalScrollBar()->setRange(0, std::max(0, widest + 2 * scaledSize(textMargin) + space - width));
}

int TextPane::numbersWidth() const
{
    if (!m_settings.lineNumbers) {
        return 0;
    }
    const QString largest = QString::number(std::max(999, m_rows->largestNumber(m_document.lineCount())));
    return qCeil(QFontMetricsF(m_metrics->font()).horizontalAdvance(largest)) + scaledSize(8);
}

int TextPane::gutterWidth() const
{
    if (!m_settings.showGutter) {
        return 0;
    }
    const int buttons = m_decorator ? m_decorator->buttonCount() * scaledSize(buttonWidth) : 0;
    return buttons + scaledSize(bookmarkWidth) + numbersWidth();
}

QRect TextPane::gutterRectangle() const
{
    const int width = gutterWidth();
    const int left = m_settings.gutterOnRight ? viewport()->width() - width : 0;
    return {left, 0, width, viewport()->height()};
}

QRect TextPane::textRectangle() const
{
    const int width = gutterWidth();
    return {m_settings.gutterOnRight ? 0 : width, 0, std::max(1, viewport()->width() - width), viewport()->height()};
}

int TextPane::textLeft() const
{
    return textRectangle().left() + scaledSize(textMargin);
}

int TextPane::topLine() const
{
    return verticalScrollBar()->value();
}

int TextPane::yOfScreenLine(int screenLine) const
{
    return (screenLine - topLine()) * m_metrics->lineHeight();
}

int TextPane::screenLineAt(int y) const
{
    return topLine() + qFloor(qreal(y) / m_metrics->lineHeight());
}

int TextPane::rowAt(int y) const
{
    return heights().placeAt(screenLineAt(y)).row;
}

int TextPane::firstVisibleRow() const
{
    return heights().placeAt(topLine()).row;
}

int TextPane::visibleRowCount() const
{
    const int lines = std::max(1, viewport()->height() / m_metrics->lineHeight());
    return heights().placeAt(topLine() + lines - 1).row - firstVisibleRow() + 1;
}

TextPane::PanePlace TextPane::placeAt(QPoint point) const
{
    const RowHeights::Place place = heights().placeAt(screenLineAt(point.y()));
    PanePlace found{place.row, place.part, 0};
    if (place.row >= m_rows->rowCount()) {
        return found;
    }
    const TextRow row = m_rows->row(place.row);
    if (row.hasLine()) {
        const LineLayout& layout = layoutOf(row.line);
        found.part = std::min(place.part, layout.partCount() - 1);
        const qreal x = point.x() - textRectangle().left() - scaledSize(textMargin) + horizontalScrollBar()->value();
        // Below the last part of a row that is higher on the other side.
        found.column = place.part > found.part ? layout.partEnd(found.part) : layout.columnAt(found.part, x);
    }
    return found;
}

TextPosition TextPane::positionAt(QPoint point) const
{
    const PanePlace place = placeAt(point);
    return positionOf(place.row, place.column);
}

int TextPane::displayColumnAt(QPoint point) const
{
    const qreal x = point.x() - textRectangle().left() - scaledSize(textMargin) + horizontalScrollBar()->value();
    return std::max(0, qRound(x / m_metrics->spaceWidth()));
}

TextPane::PanePlace TextPane::caretPlace() const
{
    const int row = caretRow();
    if (m_gapRow >= 0 || m_rows->rowCount() == 0) {
        return {row, 0, 0};
    }
    return {row, layoutOf(m_caret.line).partOf(m_caret.column), m_caret.column};
}

qreal TextPane::xInRow(const PanePlace& place) const
{
    if (place.row >= m_rows->rowCount()) {
        return 0;
    }
    const TextRow row = m_rows->row(place.row);
    return row.hasLine() ? layoutOf(row.line).xOf(place.column, place.part) : 0;
}

QRect TextPane::caretRectangle() const
{
    const PanePlace place = caretPlace();
    const qreal x = textRectangle().left() + scaledSize(textMargin) + xInRow(place) - horizontalScrollBar()->value();
    const int y = yOfScreenLine(heights().startOfRow(place.row) + place.part);
    int width = 2;
    if (m_overwriting) {
        width = qCeil(m_metrics->spaceWidth());
        if (m_gapRow < 0 && m_caret.column < m_document.lineLength(m_caret.line)) {
            const int next = nextCharacter(m_document.line(m_caret.line), m_caret.column);
            const LineLayout& layout = layoutOf(m_caret.line);
            if (layout.partOf(next) == place.part) {
                width = std::max(2, qCeil(qAbs(layout.xOf(next, place.part) - layout.xOf(m_caret.column, place.part))));
            }
        }
    }
    return {qRound(x), y, width, m_metrics->lineHeight()};
}

void TextPane::ensureCaretVisible()
{
    updateScrollBars();
    const PanePlace place = caretPlace();
    const int line = heights().startOfRow(place.row) + place.part;
    const int page = std::max(1, viewport()->height() / m_metrics->lineHeight());
    QScrollBar* vertical = verticalScrollBar();
    if (line < vertical->value()) {
        vertical->setValue(line);
    } else if (line >= vertical->value() + page) {
        vertical->setValue(line - page + 1);
    }
    if (m_settings.wordWrap) {
        return;
    }
    const int x = qRound(xInRow(place));
    const int room = textRectangle().width() - 2 * scaledSize(textMargin);
    const int space = qCeil(m_metrics->spaceWidth());
    QScrollBar* horizontal = horizontalScrollBar();
    if (x < horizontal->value()) {
        horizontal->setValue(std::max(0, x - space * 4));
    } else if (x + space > horizontal->value() + room) {
        horizontal->setMaximum(std::max(horizontal->maximum(), x + space * 5 - room));
        horizontal->setValue(x + space * 4 - room);
    }
}

void TextPane::showRow(int row)
{
    updateScrollBars();
    const int page = std::max(1, viewport()->height() / m_metrics->lineHeight());
    const int line = heights().startOfRow(row);
    if (line < topLine() || line >= topLine() + page) {
        verticalScrollBar()->setValue(line - page / 2);
    }
}

QRect TextPane::buttonRectangle(int index, int y) const
{
    return {gutterRectangle().left() + index * scaledSize(buttonWidth), y, scaledSize(buttonWidth), m_metrics->lineHeight()};
}

QRect TextPane::collapseBox(int y) const
{
    const QRect gutter = gutterRectangle();
    return {gutter.left() + scaledSize(2), y + (m_metrics->lineHeight() - scaledSize(collapseBoxSize)) / 2, scaledSize(collapseBoxSize), scaledSize(collapseBoxSize)};
}

int TextPane::buttonAt(QPoint point, int row) const
{
    if (!m_decorator || row >= m_rows->rowCount() || !gutterRectangle().contains(point)) {
        return -1;
    }
    const int y = yOfScreenLine(heights().startOfRow(row));
    const int count = int(m_decorator->decoration(row).buttons.size());
    for (int index = 0; index < count; ++index) {
        if (buttonRectangle(index, y).contains(point)) {
            return index;
        }
    }
    return -1;
}

} // namespace chrono_compare
