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

#include "picturecompare/picture_pixels.h"

#include <QColor>
#include <QPoint>
#include <QWidget>

#include <optional>

// --- Version ------------------------------------------------------------
// picture_pixel_grid.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// The pixels around one place of a picture, each as a square.
class PicturePixelGrid : public QWidget
{
    Q_OBJECT

public:
    explicit PicturePixelGrid(QWidget* parent = nullptr);

    void setBackground(const QColor& background);
    // The place is one of the picture, which may not reach there.
    void showPixels(const PicturePixels& pixels, std::optional<QPoint> place);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    PicturePixels m_pixels;
    std::optional<QPoint> m_place;
    QColor m_background;
};

} // namespace chrono_compare
