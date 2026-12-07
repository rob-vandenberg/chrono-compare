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

#include "picturecompare/picture_colors.h"
#include "picturecompare/picture_viewport.h"

#include <QWidget>

#include <optional>

class QLabel;
class QSlider;
class QToolButton;

// --- Version ------------------------------------------------------------
// picture_controls.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

class PicturePixelGrid;
class PictureSession;

// What stands next to the difference: the offset, the zoom, the tolerance or the blend, and the pixels at the pointer.
class PictureControls : public QWidget
{
    Q_OBJECT

public:
    PictureControls(PictureSession& session, PictureViewport& viewport, QWidget* parent = nullptr);

    void setColors(const PictureColors& colors);
    // A place of the canvas.
    void showPlace(std::optional<QPoint> place);

    QSlider* toleranceSlider() const { return m_level; }
    QSlider* zoomSlider() const { return m_zoom; }
    QToolButton* offsetButton() const { return m_offset; }
    QString placeText() const;
    QString colorText(bool left) const;

signals:
    void shadedToggled(bool isShaded);
    void blendToggled();

private:
    QToolButton* button(const QString& icon, const QString& tip);
    void showSession();
    void showViewport();
    void setLevel(int value);

    PictureSession& m_session;
    PictureViewport& m_viewport;
    QToolButton* m_offset;
    QLabel* m_zoomText;
    QSlider* m_zoom;
    QToolButton* m_actualSize;
    QToolButton* m_fit;
    QLabel* m_levelCaption;
    QLabel* m_levelText;
    QSlider* m_level;
    QToolButton* m_shaded;
    QToolButton* m_blendToggle;
    QLabel* m_place;
    PicturePixelGrid* m_grids[2];
    QLabel* m_pixels[2];
    std::optional<QPoint> m_shown;
    bool m_showing = false;
};

} // namespace chrono_compare
