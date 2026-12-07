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

#include "picturecompare/picture_pixels.h"

#include <new>

// --- Version ------------------------------------------------------------
// picture_pixels.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

bool isPictureSizeAllowed(qint64 width, qint64 height, int bytesPerPixel)
{
    constexpr qint64 longest = 1 << 24;
    return width > 0 && height > 0 && width <= longest && height <= longest
        && width * height <= largestPictureBytes / bytesPerPixel;
}

PicturePixels::PicturePixels(QSize size, std::shared_ptr<const PicturePixel> pixels)
    : m_size(pixels ? size : QSize(0, 0))
    , m_pixels(std::move(pixels))
{
}

std::shared_ptr<PicturePixel> PicturePixels::room(QSize size)
{
    if (!isPictureSizeAllowed(size.width(), size.height())) {
        return {};
    }
    auto* pixels = new (std::nothrow) PicturePixel[size_t(size.width()) * size_t(size.height())];
    return pixels == nullptr ? nullptr : std::shared_ptr<PicturePixel>(pixels, std::default_delete<PicturePixel[]>());
}

} // namespace chrono_compare
