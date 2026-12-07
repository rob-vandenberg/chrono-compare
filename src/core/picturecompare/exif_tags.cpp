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

#include "picturecompare/exif_tags.h"

#include <QCoreApplication>

#include <algorithm>
#include <iterator>

// --- Version ------------------------------------------------------------
// exif_tags.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr const char* context = "PictureMetadata";

using enum ExifGroup;
using enum ExifMeaning;

constexpr ExifTag tags[] = {
    {Image, 0x010d, QT_TRANSLATE_NOOP("PictureMetadata", "Document name")},
    {Image, 0x010e, QT_TRANSLATE_NOOP("PictureMetadata", "Image description")},
    {Image, 0x010f, QT_TRANSLATE_NOOP("PictureMetadata", "Make")},
    {Image, 0x0110, QT_TRANSLATE_NOOP("PictureMetadata", "Model")},
    {Image, 0x0103, QT_TRANSLATE_NOOP("PictureMetadata", "Compression")},
    {Image, 0x0106, QT_TRANSLATE_NOOP("PictureMetadata", "Photometric interpretation")},
    {Image, 0x0112, QT_TRANSLATE_NOOP("PictureMetadata", "Orientation"), Named},
    {Image, 0x011a, QT_TRANSLATE_NOOP("PictureMetadata", "X resolution")},
    {Image, 0x011b, QT_TRANSLATE_NOOP("PictureMetadata", "Y resolution")},
    {Image, 0x0128, QT_TRANSLATE_NOOP("PictureMetadata", "Resolution unit"), Named},
    {Image, 0x0131, QT_TRANSLATE_NOOP("PictureMetadata", "Software")},
    {Image, 0x0132, QT_TRANSLATE_NOOP("PictureMetadata", "Date/time"), Date},
    {Image, 0x013b, QT_TRANSLATE_NOOP("PictureMetadata", "Artist")},
    {Image, 0x013c, QT_TRANSLATE_NOOP("PictureMetadata", "Host computer")},
    {Image, 0x0213, QT_TRANSLATE_NOOP("PictureMetadata", "YCbCr positioning"), Named},
    {Image, 0x8298, QT_TRANSLATE_NOOP("PictureMetadata", "Copyright")},
    {Image, 0x8769, QT_TRANSLATE_NOOP("PictureMetadata", "Exif offset")},
    {Image, 0x8825, QT_TRANSLATE_NOOP("PictureMetadata", "GPS offset")},
    {Camera, 0x829a, QT_TRANSLATE_NOOP("PictureMetadata", "Exposure time"), ExposureTime},
    {Camera, 0x829d, QT_TRANSLATE_NOOP("PictureMetadata", "F number"), FNumber},
    {Camera, 0x8822, QT_TRANSLATE_NOOP("PictureMetadata", "Exposure program"), Named},
    {Camera, 0x8827, QT_TRANSLATE_NOOP("PictureMetadata", "ISO speed")},
    {Camera, 0x9000, QT_TRANSLATE_NOOP("PictureMetadata", "Exif version"), Version},
    {Camera, 0x9003, QT_TRANSLATE_NOOP("PictureMetadata", "Date/time original"), Date},
    {Camera, 0x9004, QT_TRANSLATE_NOOP("PictureMetadata", "Date/time digitized"), Date},
    {Camera, 0x9010, QT_TRANSLATE_NOOP("PictureMetadata", "Time zone")},
    {Camera, 0x9011, QT_TRANSLATE_NOOP("PictureMetadata", "Time zone original")},
    {Camera, 0x9012, QT_TRANSLATE_NOOP("PictureMetadata", "Time zone digitized")},
    {Camera, 0x9101, QT_TRANSLATE_NOOP("PictureMetadata", "Components configuration")},
    {Camera, 0x9102, QT_TRANSLATE_NOOP("PictureMetadata", "Compressed bits per pixel")},
    {Camera, 0x9201, QT_TRANSLATE_NOOP("PictureMetadata", "Shutter speed")},
    {Camera, 0x9202, QT_TRANSLATE_NOOP("PictureMetadata", "Aperture")},
    {Camera, 0x9203, QT_TRANSLATE_NOOP("PictureMetadata", "Brightness")},
    {Camera, 0x9204, QT_TRANSLATE_NOOP("PictureMetadata", "Exposure bias")},
    {Camera, 0x9205, QT_TRANSLATE_NOOP("PictureMetadata", "Maximum aperture")},
    {Camera, 0x9206, QT_TRANSLATE_NOOP("PictureMetadata", "Subject distance")},
    {Camera, 0x9207, QT_TRANSLATE_NOOP("PictureMetadata", "Metering mode"), Named},
    {Camera, 0x9208, QT_TRANSLATE_NOOP("PictureMetadata", "Light source"), Named},
    {Camera, 0x9209, QT_TRANSLATE_NOOP("PictureMetadata", "Flash"), Named},
    {Camera, 0x920a, QT_TRANSLATE_NOOP("PictureMetadata", "Focal length"), Millimeters},
    {Camera, 0x9286, QT_TRANSLATE_NOOP("PictureMetadata", "User comment"), Comment},
    {Camera, 0x9290, QT_TRANSLATE_NOOP("PictureMetadata", "Date/time subseconds")},
    {Camera, 0x9291, QT_TRANSLATE_NOOP("PictureMetadata", "Date/time original subseconds")},
    {Camera, 0x9292, QT_TRANSLATE_NOOP("PictureMetadata", "Date/time digitized subseconds")},
    {Camera, 0xa001, QT_TRANSLATE_NOOP("PictureMetadata", "Color space"), Named},
    {Camera, 0xa002, QT_TRANSLATE_NOOP("PictureMetadata", "Image width")},
    {Camera, 0xa003, QT_TRANSLATE_NOOP("PictureMetadata", "Image height")},
    {Camera, 0xa20e, QT_TRANSLATE_NOOP("PictureMetadata", "Focal plane X resolution")},
    {Camera, 0xa20f, QT_TRANSLATE_NOOP("PictureMetadata", "Focal plane Y resolution")},
    {Camera, 0xa210, QT_TRANSLATE_NOOP("PictureMetadata", "Focal plane resolution unit"), Named},
    {Camera, 0xa401, QT_TRANSLATE_NOOP("PictureMetadata", "Custom rendered"), Named},
    {Camera, 0xa402, QT_TRANSLATE_NOOP("PictureMetadata", "Exposure mode"), Named},
    {Camera, 0xa403, QT_TRANSLATE_NOOP("PictureMetadata", "White balance"), Named},
    {Camera, 0xa404, QT_TRANSLATE_NOOP("PictureMetadata", "Digital zoom ratio")},
    {Camera, 0xa405, QT_TRANSLATE_NOOP("PictureMetadata", "Focal length in 35 mm film"), Millimeters},
    {Camera, 0xa406, QT_TRANSLATE_NOOP("PictureMetadata", "Scene capture type"), Named},
    {Camera, 0xa408, QT_TRANSLATE_NOOP("PictureMetadata", "Contrast"), Named},
    {Camera, 0xa409, QT_TRANSLATE_NOOP("PictureMetadata", "Saturation"), Named},
    {Camera, 0xa40a, QT_TRANSLATE_NOOP("PictureMetadata", "Sharpness"), Named},
    {Camera, 0xa430, QT_TRANSLATE_NOOP("PictureMetadata", "Camera owner")},
    {Camera, 0xa431, QT_TRANSLATE_NOOP("PictureMetadata", "Camera serial number")},
    {Camera, 0xa433, QT_TRANSLATE_NOOP("PictureMetadata", "Lens make")},
    {Camera, 0xa434, QT_TRANSLATE_NOOP("PictureMetadata", "Lens model")},
    {Gps, 0x0001, QT_TRANSLATE_NOOP("PictureMetadata", "Latitude reference")},
    {Gps, 0x0002, QT_TRANSLATE_NOOP("PictureMetadata", "Latitude")},
    {Gps, 0x0003, QT_TRANSLATE_NOOP("PictureMetadata", "Longitude reference")},
    {Gps, 0x0004, QT_TRANSLATE_NOOP("PictureMetadata", "Longitude")},
    {Gps, 0x0005, QT_TRANSLATE_NOOP("PictureMetadata", "Altitude reference")},
    {Gps, 0x0006, QT_TRANSLATE_NOOP("PictureMetadata", "Altitude")},
    {Gps, 0x0007, QT_TRANSLATE_NOOP("PictureMetadata", "Time (UTC)")},
    {Gps, 0x0010, QT_TRANSLATE_NOOP("PictureMetadata", "Direction reference")},
    {Gps, 0x0011, QT_TRANSLATE_NOOP("PictureMetadata", "Direction")},
    {Gps, 0x0012, QT_TRANSLATE_NOOP("PictureMetadata", "Map datum")},
    {Gps, 0x001d, QT_TRANSLATE_NOOP("PictureMetadata", "Date"), Date},
};

struct ValueName
{
    quint16 tag;
    qint64 value;
    const char* name;
};

constexpr ValueName valueNames[] = {
    {0x0112, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Normal")},
    {0x0112, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Flipped horizontally")},
    {0x0112, 3, QT_TRANSLATE_NOOP("PictureMetadata", "Rotated 180 degrees")},
    {0x0112, 4, QT_TRANSLATE_NOOP("PictureMetadata", "Flipped vertically")},
    {0x0112, 5, QT_TRANSLATE_NOOP("PictureMetadata", "Flipped horizontally, rotated 270 degrees")},
    {0x0112, 6, QT_TRANSLATE_NOOP("PictureMetadata", "Rotated 90 degrees")},
    {0x0112, 7, QT_TRANSLATE_NOOP("PictureMetadata", "Flipped horizontally, rotated 90 degrees")},
    {0x0112, 8, QT_TRANSLATE_NOOP("PictureMetadata", "Rotated 270 degrees")},
    {0x0128, 1, QT_TRANSLATE_NOOP("PictureMetadata", "None")},
    {0x0128, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Inches")},
    {0x0128, 3, QT_TRANSLATE_NOOP("PictureMetadata", "Centimeters")},
    {0xa210, 1, QT_TRANSLATE_NOOP("PictureMetadata", "None")},
    {0xa210, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Inches")},
    {0xa210, 3, QT_TRANSLATE_NOOP("PictureMetadata", "Centimeters")},
    {0x0213, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Centered")},
    {0x0213, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Co-sited")},
    {0x8822, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Not defined")},
    {0x8822, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Manual")},
    {0x8822, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Normal program")},
    {0x8822, 3, QT_TRANSLATE_NOOP("PictureMetadata", "Aperture priority")},
    {0x8822, 4, QT_TRANSLATE_NOOP("PictureMetadata", "Shutter priority")},
    {0x8822, 5, QT_TRANSLATE_NOOP("PictureMetadata", "Creative program")},
    {0x8822, 6, QT_TRANSLATE_NOOP("PictureMetadata", "Action program")},
    {0x8822, 7, QT_TRANSLATE_NOOP("PictureMetadata", "Portrait mode")},
    {0x8822, 8, QT_TRANSLATE_NOOP("PictureMetadata", "Landscape mode")},
    {0x9207, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Unknown")},
    {0x9207, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Average")},
    {0x9207, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Center weighted average")},
    {0x9207, 3, QT_TRANSLATE_NOOP("PictureMetadata", "Spot")},
    {0x9207, 4, QT_TRANSLATE_NOOP("PictureMetadata", "Multiple spots")},
    {0x9207, 5, QT_TRANSLATE_NOOP("PictureMetadata", "Pattern")},
    {0x9207, 6, QT_TRANSLATE_NOOP("PictureMetadata", "Partial")},
    {0x9208, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Unknown")},
    {0x9208, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Daylight")},
    {0x9208, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Fluorescent")},
    {0x9208, 3, QT_TRANSLATE_NOOP("PictureMetadata", "Tungsten")},
    {0x9208, 4, QT_TRANSLATE_NOOP("PictureMetadata", "Flash")},
    {0x9208, 9, QT_TRANSLATE_NOOP("PictureMetadata", "Fine weather")},
    {0x9208, 10, QT_TRANSLATE_NOOP("PictureMetadata", "Cloudy weather")},
    {0x9208, 11, QT_TRANSLATE_NOOP("PictureMetadata", "Shade")},
    {0x9209, 0x00, QT_TRANSLATE_NOOP("PictureMetadata", "Not fired")},
    {0x9209, 0x01, QT_TRANSLATE_NOOP("PictureMetadata", "Fired")},
    {0x9209, 0x09, QT_TRANSLATE_NOOP("PictureMetadata", "Fired, on")},
    {0x9209, 0x10, QT_TRANSLATE_NOOP("PictureMetadata", "Not fired, off")},
    {0x9209, 0x18, QT_TRANSLATE_NOOP("PictureMetadata", "Not fired, automatic")},
    {0x9209, 0x19, QT_TRANSLATE_NOOP("PictureMetadata", "Fired, automatic")},
    {0x9209, 0x20, QT_TRANSLATE_NOOP("PictureMetadata", "No flash")},
    {0xa001, 1, QT_TRANSLATE_NOOP("PictureMetadata", "sRGB")},
    {0xa001, 0xffff, QT_TRANSLATE_NOOP("PictureMetadata", "Uncalibrated")},
    {0xa401, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Normal")},
    {0xa401, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Custom")},
    {0xa402, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Automatic")},
    {0xa402, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Manual")},
    {0xa402, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Automatic bracket")},
    {0xa403, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Automatic")},
    {0xa403, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Manual")},
    {0xa406, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Standard")},
    {0xa406, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Landscape")},
    {0xa406, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Portrait")},
    {0xa406, 3, QT_TRANSLATE_NOOP("PictureMetadata", "Night scene")},
    {0xa408, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Normal")},
    {0xa408, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Soft")},
    {0xa408, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Hard")},
    {0xa409, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Normal")},
    {0xa409, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Low")},
    {0xa409, 2, QT_TRANSLATE_NOOP("PictureMetadata", "High")},
    {0xa40a, 0, QT_TRANSLATE_NOOP("PictureMetadata", "Normal")},
    {0xa40a, 1, QT_TRANSLATE_NOOP("PictureMetadata", "Soft")},
    {0xa40a, 2, QT_TRANSLATE_NOOP("PictureMetadata", "Hard")},
};

} // namespace

const ExifTag* findExifTag(ExifGroup group, quint16 number)
{
    const auto* found = std::ranges::find_if(
        tags, [group, number](const ExifTag& tag) { return tag.group == group && tag.number == number; });
    return found == std::end(tags) ? nullptr : found;
}

QString exifTagName(const ExifTag& tag)
{
    return QCoreApplication::translate(context, tag.name);
}

QString exifGroupName(ExifGroup group)
{
    switch (group) {
    case Image:
        return QCoreApplication::translate("PictureMetadata", "Image");
    case Camera:
        return QCoreApplication::translate("PictureMetadata", "Camera");
    case Gps:
        break;
    }
    return QCoreApplication::translate("PictureMetadata", "GPS");
}

QString exifValueName(quint16 tag, qint64 value)
{
    const auto* found = std::ranges::find_if(
        valueNames, [tag, value](const ValueName& name) { return name.tag == tag && name.value == value; });
    return found == std::end(valueNames) ? QString() : QCoreApplication::translate(context, found->name);
}

} // namespace chrono_compare
