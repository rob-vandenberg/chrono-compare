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
#include "picturecompare/picture_strips.h"

// --- Version ------------------------------------------------------------
// picture_transform.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// How a picture is turned: mirrored first, then turned clockwise.
struct PictureTurn
{
    bool mirrored = false;
    int quarters = 0; // 0 to 3

    bool isNone() const { return !mirrored && quarters == 0; }
    void rotateRight() { quarters = (quarters + 1) % 4; }
    void rotateLeft() { quarters = (quarters + 3) % 4; }
    void flipHorizontally();
    void flipVertically();

    bool operator==(const PictureTurn& other) const = default;
};

// The turned picture; empty when it was cancelled or there is no room for it.
PicturePixels turnedPicture(const PicturePixels& picture, PictureTurn turn, const PictureCancelled& isCancelled = {});

// The sizes of two pictures once the smaller one is enlarged until both have the same width or the same height.
struct PictureSizes
{
    QSize left;
    QSize right;
};
PictureSizes autoScaledSizes(QSize left, QSize right);

PicturePixels scaledPicture(const PicturePixels& picture, QSize size, const PictureCancelled& isCancelled = {});
// Half the size, each pixel the mean of four: to show a large picture small.
PicturePixels halvedPicture(const PicturePixels& picture, const PictureCancelled& isCancelled = {});

} // namespace chrono_compare
