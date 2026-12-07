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

#include "help/licence_scroll_bar.h"

#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionSlider>

// --- Version ------------------------------------------------------------
// licence_scroll_bar.cpp 0.4.47

// --- Version history ----------------------------------------------------
// v0.4.47: Initial release: the About box's scroll bar beside the licence text, outside its border

namespace chrono_compare {

namespace {

// A small filled triangle pointing up or down in the middle of the arrow's square.
void drawArrow(QPainter& painter, const QRect& box, bool up, const QColor& color)
{
    const double half = box.width() / 4.0;
    const QPointF middle = QRectF(box).center();
    const double tip = up ? -half / 2 : half / 2;
    QPainterPath path;
    path.moveTo(middle.x() - half, middle.y() - tip);
    path.lineTo(middle.x() + half, middle.y() - tip);
    path.lineTo(middle.x(), middle.y() + tip);
    path.closeSubpath();
    painter.fillPath(path, color);
}

} // namespace

LicenceScrollBar::LicenceScrollBar(QScrollBar* followed, QWidget* parent)
    : QScrollBar(Qt::Vertical, parent)
{
    setRange(followed->minimum(), followed->maximum());
    setPageStep(followed->pageStep());
    setSingleStep(followed->singleStep());
    setValue(followed->value());
    connect(followed, &QScrollBar::rangeChanged, this, [this, followed](int minimum, int maximum) {
        setPageStep(followed->pageStep());
        setSingleStep(followed->singleStep());
        setRange(minimum, maximum);
    });
    connect(followed, &QScrollBar::valueChanged, this, &QScrollBar::setValue);
    connect(this, &QScrollBar::valueChanged, followed, &QScrollBar::setValue);
}

void LicenceScrollBar::setColors(const QColor& track, const QColor& border, const QColor& handle)
{
    m_track = track;
    m_border = border;
    m_handle = handle;
    update();
}

void LicenceScrollBar::paintEvent(QPaintEvent*)
{
    QStyleOptionSlider option;
    initStyleOption(&option);
    QPainter painter(this);
    painter.fillRect(rect(), m_track);
    painter.setPen(m_border);
    painter.drawRect(rect().adjusted(0, 0, -1, -1));
    const QRect up = style()->subControlRect(QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSubLine, this);
    const QRect down = style()->subControlRect(QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarAddLine, this);
    const QRect handle = style()->subControlRect(QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSlider, this);
    drawArrow(painter, up, true, m_handle);
    drawArrow(painter, down, false, m_handle);
    if (maximum() > minimum()) {
        const int inset = std::max(2, width() / 6);
        painter.fillRect(handle.adjusted(inset, 1, -inset, -1), m_handle);
    }
}

} // namespace chrono_compare
