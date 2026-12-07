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

#include <QString>

// --- Version ------------------------------------------------------------
// exif_tags.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

enum class ExifGroup { Image, Camera, Gps };
enum class ExifMeaning { Plain, Date, ExposureTime, FNumber, Millimeters, Comment, Version, Named };

struct ExifTag
{
    ExifGroup group;
    quint16 number;
    const char* name; // untranslated
    ExifMeaning meaning = ExifMeaning::Plain;
};

// Null: not one that is known.
const ExifTag* findExifTag(ExifGroup group, quint16 number);
QString exifTagName(const ExifTag& tag);
QString exifGroupName(ExifGroup group);
// What a number stands for in an entry whose meaning is Named; empty when it is not known.
QString exifValueName(quint16 tag, qint64 value);

} // namespace chrono_compare
