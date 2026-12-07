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

#include "picturecompare/picture_viewport.h"

#include <algorithm>
#include <iterator>

// --- Version ------------------------------------------------------------
// picture_viewport.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr double steps[] = {0.01, 0.015, 0.02, 0.03, 0.05, 0.07, 0.1, 0.15, 0.2, 0.25, 0.33, 0.5, 0.67,
                            0.75, 1,     1.5,  2,    3,    4,    6,   8,    12,  16,   24,   32};
constexpr double tiny = 0.001;

QPointF middleOf(const QRect& rect)
{
    return QRectF(rect).center();
}

} // namespace

void PictureViewport::setCanvas(const QRect& canvas)
{
    if (m_canvas == canvas) {
        return;
    }
    const bool wasEmpty = m_canvas.isEmpty();
    m_canvas = canvas;
    if (wasEmpty || m_isFitting) {
        m_center = middleOf(canvas);
    }
    follow();
    emit changed();
}

void PictureViewport::setRoom(const QObject* pane, QSize room)
{
    if (!m_rooms.contains(pane)) {
        connect(pane, &QObject::destroyed, this, [this, pane] { m_rooms.remove(pane); });
    }
    if (m_rooms.value(pane) != room) {
        m_rooms.insert(pane, room);
        follow();
        emit changed();
    }
}

double PictureViewport::fittingZoom() const
{
    double zoom = largestZoom;
    for (const QSize& room : m_rooms) {
        if (!room.isEmpty() && !m_canvas.isEmpty()) {
            zoom = std::min({zoom, double(room.width()) / m_canvas.width(), double(room.height()) / m_canvas.height()});
        }
    }
    return std::max(zoom, tiny);
}

double PictureViewport::smallestZoom() const
{
    return std::min(fittingZoom(), 1.0);
}

void PictureViewport::follow()
{
    if (m_isFitting) {
        m_zoom = fittingZoom();
    }
}

void PictureViewport::setZoom(double zoom)
{
    setZoom(zoom, m_center);
}

void PictureViewport::setZoom(double zoom, QPointF around)
{
    const double next = std::clamp(zoom, smallestZoom(), largestZoom);
    m_center = around + (m_center - around) * (m_zoom / next);
    m_zoom = next;
    m_isFitting = false;
    setCenter(m_center);
    emit changed();
}

void PictureViewport::zoomIn()
{
    const auto* next = std::upper_bound(std::begin(steps), std::end(steps), m_zoom + tiny);
    setZoom(next == std::end(steps) ? largestZoom : *next);
}

void PictureViewport::zoomOut()
{
    const auto* next = std::lower_bound(std::begin(steps), std::end(steps), m_zoom - tiny);
    setZoom(next == std::begin(steps) ? smallestZoom() : *std::prev(next));
}

void PictureViewport::fit()
{
    m_isFitting = true;
    m_center = middleOf(m_canvas);
    follow();
    emit changed();
}

void PictureViewport::setCenter(QPointF center)
{
    const QRectF canvas(m_canvas);
    const QPointF within(std::clamp(center.x(), canvas.left(), canvas.right()),
                         std::clamp(center.y(), canvas.top(), canvas.bottom()));
    if (within != m_center) {
        m_center = within;
        emit changed();
    }
}

} // namespace chrono_compare
