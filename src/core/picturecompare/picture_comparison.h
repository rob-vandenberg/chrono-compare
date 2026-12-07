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

#include "picturecompare/picture_settings.h"
#include "picturecompare/picture_strips.h"

#include <QPoint>
#include <QRect>

// --- Version ------------------------------------------------------------
// picture_comparison.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// The colors of the tolerance mode.
struct PictureDifferenceColors
{
    PicturePixel same = 0xffc0c0c0;
    PicturePixel similar = 0xff0000ff;
    PicturePixel different = 0xffff0000;

    bool operator==(const PictureDifferenceColors& other) const = default;
};

struct PictureCompareRequest
{
    PicturePixels left{};
    PicturePixels right{};
    QPoint offset{};       // of the right picture's top left corner, in the left picture
    PictureMode mode = PictureMode::Tolerance;
    int tolerance = 0;     // the greatest difference that is unimportant
    int blendPercent = 50; // of the left picture
    bool ignoreUnimportant = false;
    QList<PictureReplacement> replacements{};
    PictureDifferenceColors colors{};
    bool isShaded = true;  // the colors as bright as the pictures are there
};

struct PictureDifference
{
    enum class Outcome { Finished, Cancelled, NoRoom };
    Outcome outcome = Outcome::Finished;
    QRect overlap{}; // where both pictures are, in the left picture
    PicturePixels picture{}; // of the overlap
    qint64 same = 0;
    qint64 similar = 0;   // unimportant differences
    qint64 different = 0; // important ones
    qint64 leftOnly = 0;
    qint64 rightOnly = 0;
    int greatest = 0;     // the greatest difference of a channel

    qint64 important() const { return different + leftOnly + rightOnly; }
};

// How far two pixels are apart: the difference of the channel that differs most. Invisible pixels are the same.
int pixelDifference(PicturePixel left, PicturePixel right);

// The overlap of two pictures, in the left one.
QRect pictureOverlap(QSize left, QSize right, QPoint offset);
// The nearest offset at which the pictures still overlap.
QPoint offsetWithin(QSize left, QSize right, QPoint offset);

// Compares the two where they overlap. Not for the GUI thread.
PictureDifference comparePictures(const PictureCompareRequest& request, const PictureCancelled& isCancelled = {});

} // namespace chrono_compare
