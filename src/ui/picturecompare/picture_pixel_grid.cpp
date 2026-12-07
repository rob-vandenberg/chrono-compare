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

#include "picturecompare/picture_pixel_grid.h"

#include "settings/program_scale.h"

#include <QPainter>

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_pixel_grid.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr int around = 4; // pixels on each side of the middle one
constexpr int count = 2 * around + 1;
constexpr int squareSize = 12;

} // namespace

PicturePixelGrid::PicturePixelGrid(QWidget* parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    whenScaled(this, [this] {
        updateGeometry();
        update();
    });
}

void PicturePixelGrid::setBackground(const QColor& background)
{
    m_background = background;
    update();
}

void PicturePixelGrid::showPixels(const PicturePixels& pixels, std::optional<QPoint> place)
{
    m_pixels = pixels;
    m_place = place;
    update();
}

QSize PicturePixelGrid::sizeHint() const
{
    const int side = scaledSize(squareSize * count);
    return {side, side};
}

QSize PicturePixelGrid::minimumSizeHint() const
{
    return sizeHint() / 2;
}

void PicturePixelGrid::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const int square = std::max(2, std::min(width(), height()) / count);
    painter.fillRect(0, 0, square * count, square * count, m_background);
    if (!m_place) {
        return;
    }
    for (int row = 0; row < count; ++row) {
        for (int column = 0; column < count; ++column) {
            const QPoint pixel = *m_place + QPoint(column - around, row - around);
            if (m_pixels.contains(pixel.x(), pixel.y())) {
                painter.fillRect(column * square, row * square, square - 1, square - 1,
                                 QColor::fromRgba(m_pixels.at(pixel.x(), pixel.y())));
            }
        }
    }
    const QRect middle(around * square, around * square, square, square);
    painter.setPen(Qt::black);
    painter.drawRect(middle.adjusted(-2, -2, 1, 1));
    painter.setPen(Qt::white);
    painter.drawRect(middle.adjusted(-1, -1, 0, 0));
}

} // namespace chrono_compare
