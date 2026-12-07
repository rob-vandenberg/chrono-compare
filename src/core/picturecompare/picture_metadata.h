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

#include <QByteArrayView>
#include <QList>
#include <QString>

// --- Version ------------------------------------------------------------
// picture_metadata.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// One thing a picture file tells besides its pixels, ready to be shown.
struct PictureMetadataEntry
{
    QString group;
    QString name;
    QString value;

    bool operator==(const PictureMetadataEntry& other) const = default;
};

// The metadata of a whole picture file: EXIF and comments of JPEG, PNG, TIFF and WebP. What is damaged is left out.
QList<PictureMetadataEntry> readPictureMetadata(QByteArrayView file);

struct PictureMetadataRow
{
    QString group;
    QString name;
    QString left;
    QString right;
    bool isDifferent = false;
};

// Both sides next to each other, group by group.
QList<PictureMetadataRow> alignPictureMetadata(const QList<PictureMetadataEntry>& left,
                                               const QList<PictureMetadataEntry>& right);

} // namespace chrono_compare
