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

#include "text/line_ruler.h"

#include "settings/exact_font.h"
#include "settings/program_scale.h"
#include "text/text_metrics.h"
#include "text/text_pane.h"

#include <QPainter>
#include <QScrollBar>

// --- Version ------------------------------------------------------------
// line_ruler.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

constexpr int rulerHeight = 16;

} // namespace

LineRuler::LineRuler(QWidget* parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void LineRuler::setPane(TextPane* pane)
{
    m_pane = pane;
    connect(pane->horizontalScrollBar(), &QScrollBar::valueChanged, this, qOverload<>(&QWidget::update));
    connect(pane, &TextPane::caretMoved, this, qOverload<>(&QWidget::update));
    connect(pane, &TextPane::settingsChanged, this, qOverload<>(&QWidget::update));
}

QSize LineRuler::sizeHint() const
{
    return {scaledSize(100), scaledSize(rulerHeight)};
}

void LineRuler::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    if (!m_pane) {
        return;
    }
    const TextColors& colors = m_pane->colors();
    const TextStyle& style = colors.style(TextElement::Gutter);
    painter.fillRect(rect(), style.background);
    const qreal width = TextMetrics(m_pane->settings()).spaceWidth();
    const qreal left = m_pane->textLeft() - m_pane->horizontalScrollBar()->value();
    painter.setPen(style.text);
    QFont small = font();
    small = exactFont(small, 9 * programScale() / 100.0);
    painter.setFont(small);
    painter.setClipRect(QRectF(m_pane->textLeft(), 0, this->width(), height()));
    const int first = std::max(0, int((m_pane->textLeft() - left) / width));
    for (int column = first; left + column * width < this->width(); ++column) {
        const qreal x = left + column * width;
        const int tick = column % 10 == 0 ? scaledSize(8) : column % 5 == 0 ? scaledSize(5) : scaledSize(3);
        painter.drawLine(QPointF(x, height() - tick), QPointF(x, height()));
        if (column % 10 == 0) {
            painter.drawText(QPointF(x + scaledSize(2), scaledSize(9)), QString::number(column));
        }
    }
    const qreal caret = left + m_pane->caretDisplayColumn() * width;
    painter.fillRect(QRectF(caret - scaledSize(1), height() - scaledSize(9), scaledSize(3), scaledSize(9)), colors.bookmark);
}

} // namespace chrono_compare
