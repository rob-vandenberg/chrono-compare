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

#include <QSize>

#include <memory>

// --- Version ------------------------------------------------------------
// picture_pixels.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// One pixel: alpha, red, green, blue, from the highest byte to the lowest.
using PicturePixel = quint32;

constexpr int pixelAlpha(PicturePixel pixel) { return int(pixel >> 24); }
constexpr int pixelRed(PicturePixel pixel) { return int((pixel >> 16) & 0xff); }
constexpr int pixelGreen(PicturePixel pixel) { return int((pixel >> 8) & 0xff); }
constexpr int pixelBlue(PicturePixel pixel) { return int(pixel & 0xff); }
constexpr PicturePixel makePixel(int alpha, int red, int green, int blue)
{
    return (PicturePixel(alpha) << 24) | (PicturePixel(red) << 16) | (PicturePixel(green) << 8) | PicturePixel(blue);
}

// The room one picture may take in memory.
inline constexpr qint64 largestPictureBytes = 512LL * 1024 * 1024;
// Whether a picture of this size may take its room.
bool isPictureSizeAllowed(qint64 width, qint64 height, int bytesPerPixel = 4);

// The pixels of a picture, row after row, shared by its copies and not changed once shared.
class PicturePixels
{
public:
    PicturePixels() = default;
    // Pixels that live elsewhere, for as long as the pointer does.
    PicturePixels(QSize size, std::shared_ptr<const PicturePixel> pixels);

    // Not filled; empty when the size makes no sense, is too large, or there is no room.
    static std::shared_ptr<PicturePixel> room(QSize size);

    bool isEmpty() const { return m_size.isEmpty(); }
    QSize size() const { return m_size; }
    int width() const { return m_size.width(); }
    int height() const { return m_size.height(); }
    const PicturePixel* row(int y) const { return m_pixels.get() + qint64(y) * m_size.width(); }
    PicturePixel at(int x, int y) const { return row(y)[x]; }
    bool contains(int x, int y) const { return x >= 0 && y >= 0 && x < width() && y < height(); }
    const std::shared_ptr<const PicturePixel>& data() const { return m_pixels; }

    bool operator==(const PicturePixels& other) const = default; // the same room

private:
    QSize m_size{0, 0};
    std::shared_ptr<const PicturePixel> m_pixels;
};

} // namespace chrono_compare
