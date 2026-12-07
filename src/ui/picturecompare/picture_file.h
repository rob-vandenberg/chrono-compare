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

#include "files/file_error.h"
#include "files/file_stamp.h"
#include "formats/file_format_list.h"
#include "picturecompare/picture_metadata.h"
#include "picturecompare/picture_pixels.h"

#include <stop_token>

// --- Version ------------------------------------------------------------
// picture_file.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

class QImage;

namespace chrono_compare {

// One picture as it was read for a side.
struct PictureFile
{
    QString path{};
    PicturePixels pixels{};
    bool hasAlpha = false;
    int depth = 0;        // bits per pixel, as stored
    int pictureCount = 1; // in the file; one of them is shown
    QString typeName{};   // "png"
    FileStamp stamp{};
    std::optional<FileFormat> format{};
    QList<PictureMetadataEntry> metadata{};
    FileError error{};
};

struct PictureLoadRequest
{
    QString path{};
    QString formatPath{}; // the file whose name decides when this one has none
    QString formatId{};   // empty: detected
    FileFormatList formats{};
};

// Not for the GUI thread. The room is taken only after the size the file states was checked.
PictureFile loadPictureFile(const PictureLoadRequest& request, std::stop_token stop = {});
// A picture that is no file (the clipboard).
PictureFile pictureFileOf(const QImage& image);

} // namespace chrono_compare
