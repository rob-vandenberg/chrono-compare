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

#include <QHash>
#include <QObject>
#include <QPointF>
#include <QRect>

// --- Version ------------------------------------------------------------
// picture_viewport.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// What the panes show together: the part of the pictures, and how large. Places are pixels of the left picture;
// zoom 1 is one pixel of a picture for one of the screen.
class PictureViewport : public QObject
{
    Q_OBJECT

public:
    static constexpr double largestZoom = 32;

    using QObject::QObject;

    QRect canvas() const { return m_canvas; }
    void setCanvas(const QRect& canvas);
    // The room of a pane, in pixels of the screen, as long as there is one; the smallest decides what fits.
    void setRoom(const QObject* pane, QSize room);

    double zoom() const { return m_zoom; }
    // Around the middle, or a place that stays where it is.
    void setZoom(double zoom);
    void setZoom(double zoom, QPointF around);
    void zoomIn();
    void zoomOut();
    double smallestZoom() const;
    bool isFitting() const { return m_isFitting; }
    void fit();

    QPointF center() const { return m_center; }
    void setCenter(QPointF center);

signals:
    void changed();

private:
    double fittingZoom() const;
    void follow();

    QRect m_canvas;
    QHash<const QObject*, QSize> m_rooms;
    double m_zoom = 1;
    bool m_isFitting = true;
    QPointF m_center;
};

} // namespace chrono_compare
