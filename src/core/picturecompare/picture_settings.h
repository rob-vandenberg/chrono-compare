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

#include <QJsonObject>
#include <QList>
#include <QString>

// --- Version ------------------------------------------------------------
// picture_settings.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// How the differences of two pictures are shown.
enum class PictureMode {
    Tolerance, // same, similar and different pixels, each in its color
    Range,     // the brighter, the more different
    Blend,     // both pictures in one
};

// A color that stands for another one on the other side: an unimportant difference.
struct PictureReplacement
{
    enum class Side { Left, Right, Either };
    PicturePixel find = 0;        // alpha does not count
    PicturePixel replaceWith = 0;
    Side side = Side::Either;     // the one `find` is on

    bool matches(PicturePixel left, PicturePixel right) const;
    bool operator==(const PictureReplacement& other) const = default;
};

// What a Picture Compare session remembers besides its files.
struct PictureSettings
{
    QString description{};
    QString leftFormat{}; // the id of a file format; empty: detected
    QString rightFormat{};
    bool sameFormat = true; // the right one is the left one
    QList<PictureReplacement> replacements{};
    PictureMode mode = PictureMode::Tolerance;
    int tolerance = 25;       // 0 to 255
    int blendPercent = 50;    // of the left picture
    bool ignoreUnimportant = false;
    bool autoScale = false;
    bool compareMetadata = true;

    bool operator==(const PictureSettings& other) const = default;

    QJsonObject toJson() const;
    // What is missing or makes no sense is the default.
    static PictureSettings fromJson(const QJsonObject& object);
};

} // namespace chrono_compare
