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

#include "picturecompare/picture_strips.h"
#include "picturecompare/picture_pixels.h"

#include <QImage>

#include <vector>

// --- Version ------------------------------------------------------------
// picture_levels.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// A picture ready to be drawn at any size: itself, its half, the half of that, and so on.
struct PictureLevels
{
    std::vector<QImage> images{};

    bool isEmpty() const { return images.empty(); }
    QSize size() const { return isEmpty() ? QSize() : images.front().size(); }
};

// The same pixels, not a copy.
QImage imageOfPixels(const PicturePixels& pixels, bool hasAlpha);
// Not for the GUI thread.
PictureLevels pictureLevels(const PicturePixels& pixels, bool hasAlpha, const PictureCancelled& isCancelled = {});

} // namespace chrono_compare
