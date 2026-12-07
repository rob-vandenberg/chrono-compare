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

#include "text/thumbnail_widget.h"

#include "settings/program_scale.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>

// --- Version ------------------------------------------------------------
// thumbnail_widget.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

constexpr int barLeft = 10;
constexpr int barWidth = 24;
constexpr int margin = 4;

int strength(const std::optional<TextElement>& element)
{
    if (!element) {
        return 0;
    }
    switch (*element) {
    case TextElement::Conflict:
        return 4;
    case TextElement::ImportantDifference:
    case TextElement::Orphan:
        return 3;
    case TextElement::LeftChange:
    case TextElement::RightChange:
        return 2;
    default:
        return 1;
    }
}

} // namespace

ThumbnailWidget::ThumbnailWidget(QWidget* parent)
    : QAbstractScrollArea(parent)
    , m_colors(TextColors::forPalette(palette()))
{
    setFrameShape(QFrame::NoFrame);
    setFocusPolicy(Qt::NoFocus);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { viewport()->update(); });
}

QSize ThumbnailWidget::sizeHint() const
{
    const int bar = m_scrolling ? verticalScrollBar()->sizeHint().width() : 0;
    return {scaledSize(barLeft) + scaledSize(barWidth) + scaledSize(margin) + bar, 200};
}

void ThumbnailWidget::setRows(const QList<ThumbnailRow>& rows)
{
    m_rows = rows;
    updateScrollBar();
    viewport()->update();
}

void ThumbnailWidget::setLines(const QList<ThumbnailLine>& lines)
{
    QList<ThumbnailRow> rows;
    rows.reserve(lines.size());
    for (const ThumbnailLine& line : lines) {
        ThumbnailRow row{{}, line.left, line.right};
        if (line.kind == DifferenceKind::Important) {
            row.element = TextElement::ImportantDifference;
        } else if (line.kind == DifferenceKind::Unimportant) {
            row.element = TextElement::UnimportantDifference;
        }
        rows.append(row);
    }
    setRows(rows);
}

void ThumbnailWidget::setView(int firstRow, int rowCount)
{
    m_firstRow = firstRow;
    m_shownRows = rowCount;
    viewport()->update();
}

void ThumbnailWidget::setCurrentRow(int row)
{
    m_currentRow = row;
    viewport()->update();
}

void ThumbnailWidget::setColors(const TextColors& colors)
{
    m_colors = colors;
    m_ownColors = true;
    viewport()->update();
}

void ThumbnailWidget::setScrolling(bool scrolling)
{
    m_scrolling = scrolling;
    setVerticalScrollBarPolicy(scrolling ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    updateScrollBar();
    updateGeometry();
    viewport()->update();
}

int ThumbnailWidget::lineCount() const
{
    const int rows = int(m_rows.size());
    return m_scrolling ? rows : std::min(rows, std::max(1, viewport()->height() - 2 * scaledSize(margin)));
}

int ThumbnailWidget::lineOfRow(int row) const
{
    return m_rows.isEmpty() ? 0 : int(qint64(row) * lineCount() / m_rows.size());
}

int ThumbnailWidget::rowOfLine(int line) const
{
    // The first row that lineOfRow() puts there.
    const int lines = std::max(1, lineCount());
    return int((qint64(line) * m_rows.size() + lines - 1) / lines);
}

void ThumbnailWidget::updateScrollBar()
{
    const int page = viewport()->height() - 2 * scaledSize(margin);
    verticalScrollBar()->setPageStep(std::max(1, page));
    verticalScrollBar()->setRange(0, m_scrolling ? std::max(0, lineCount() - page) : 0);
}

QColor ThumbnailWidget::colorOf(TextElement element) const
{
    const TextStyle& style = m_colors.style(element);
    if (element >= TextElement::LeftChange && style.background.isValid()) {
        QColor color = style.background;
        color.setHsv(color.hsvHue(), std::min(255, color.hsvSaturation() * 4), color.value());
        return color;
    }
    return style.text;
}

void ThumbnailWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(viewport());
    painter.fillRect(viewport()->rect(), m_colors.style(TextElement::Gutter).background);
    const int top = scaledSize(margin) - verticalScrollBar()->value();
    const int lines = lineCount();
    const QRect bar(scaledSize(barLeft), top, scaledSize(barWidth), std::max(lines, 2));
    const auto viewArea = [&] {
        const int first = lineOfRow(m_firstRow);
        const int last = std::max(first + 2, lineOfRow(std::min(m_firstRow + m_shownRows, int(m_rows.size()))));
        return QRect(scaledSize(barLeft) - scaledSize(3), top + first - 1, scaledSize(barWidth) + scaledSize(6), last - first + 2);
    }();
    if (!m_rows.isEmpty() && m_shownRows > 0) {
        painter.fillRect(viewArea, m_colors.style(TextElement::DefaultText).background);
    }
    const int from = std::max(0, -top);
    const int to = std::min(lines, viewport()->height() - top);
    for (int line = from; line < to; ++line) {
        ThumbnailRow shown{{}, false, false};
        for (int row = rowOfLine(line); row < std::max(rowOfLine(line + 1), rowOfLine(line) + 1) && row < m_rows.size();
             ++row) {
            const ThumbnailRow& candidate = m_rows.at(row);
            if (strength(candidate.element) > strength(shown.element)) {
                shown = candidate;
            }
        }
        if (shown.element) {
            // A line on one side only is half as long.
            const int half = scaledSize(barWidth) / 2;
            const int left = scaledSize(barLeft) + (shown.left ? 0 : half);
            const int width = shown.left == shown.right ? scaledSize(barWidth) : half;
            painter.fillRect(QRect(left, top + line, width, 1), colorOf(*shown.element));
        }
    }
    const QColor ink = m_colors.style(TextElement::Gutter).text;
    painter.setPen(ink);
    painter.drawRect(bar.adjusted(-1, -1, 0, 0));
    if (m_rows.isEmpty()) {
        return;
    }
    if (m_shownRows > 0) {
        painter.drawRect(viewArea.adjusted(0, 0, -1, -1));
    }
    const int y = top + lineOfRow(m_currentRow);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_colors.bookmark);
    painter.drawPolygon(QPolygon({QPoint(scaledSize(1), y - scaledSize(4)), QPoint(scaledSize(1), y + scaledSize(4)), QPoint(scaledSize(6), y)}));
}

void ThumbnailWidget::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    updateScrollBar();
}

void ThumbnailWidget::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::PaletteChange && !m_ownColors) {
        m_colors = TextColors::forPalette(palette());
        viewport()->update();
    }
    QAbstractScrollArea::changeEvent(event);
}

void ThumbnailWidget::pick(int y)
{
    if (!m_rows.isEmpty()) {
        const int line = y - scaledSize(margin) + verticalScrollBar()->value();
        emit rowClicked(std::clamp(rowOfLine(line), 0, int(m_rows.size()) - 1));
    }
}

void ThumbnailWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        pick(event->position().toPoint().y());
    }
}

void ThumbnailWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons().testFlag(Qt::LeftButton)) {
        pick(event->position().toPoint().y());
    }
}

} // namespace chrono_compare
