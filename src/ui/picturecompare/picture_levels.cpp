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

#include "picturecompare/picture_levels.h"

#include "picturecompare/picture_transform.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_levels.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

// A picture this small is drawn fast and well enough at any size.
constexpr int smallEnough = 256;

void letGo(void* kept)
{
    delete static_cast<std::shared_ptr<const PicturePixel>*>(kept);
}

} // namespace

QImage imageOfPixels(const PicturePixels& pixels, bool hasAlpha)
{
    if (pixels.isEmpty()) {
        return {};
    }
    auto* kept = new std::shared_ptr<const PicturePixel>(pixels.data());
    return QImage(reinterpret_cast<const uchar*>(pixels.data().get()), pixels.width(), pixels.height(),
                  qsizetype(pixels.width()) * 4, hasAlpha ? QImage::Format_ARGB32 : QImage::Format_RGB32, letGo, kept);
}

PictureLevels pictureLevels(const PicturePixels& pixels, bool hasAlpha, const PictureCancelled& isCancelled)
{
    PictureLevels levels;
    for (PicturePixels level = pixels; !level.isEmpty(); level = halvedPicture(level, isCancelled)) {
        levels.images.push_back(imageOfPixels(level, hasAlpha));
        if (std::max(level.width(), level.height()) <= smallEnough) {
            break;
        }
    }
    return levels;
}

} // namespace chrono_compare
