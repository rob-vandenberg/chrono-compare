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

#include "files/text_file_reader.h"
#include "files/text_file_writer.h"
#include "formats/file_format.h"

#include <functional>
#include <stop_token>

// --- Version ------------------------------------------------------------
// text_side_file.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

struct TextSideRequest
{
    QString path{};
    FileFormat format{};
    QString encoding{}; // empty: what the format says
};

// One side of a text session as it was loaded.
struct TextSideFile
{
    FileError error{};   // why there is no text
    TextFile text{};
    FileStamp stamp{};   // of the file itself, also when it was converted
    bool exists = false; // a file that is not there is an empty text that can be saved
    bool isConverted = false;
    bool canBeSaved = true; // a conversion may have no way back
};

// Both not for the GUI thread. Loading converts first when the format asks for it.
TextSideFile loadTextSide(const TextSideRequest& request, std::stop_token stop = {},
                          const std::function<void(qint64, qint64)>& progress = {});

// Saves in one step; a converted file is converted back first.
TextSaveResult saveTextSide(const QString& path, const FileFormat& format, const TextLines& lines,
                            const TextSaveOptions& options, std::stop_token stop = {});

// The options of reading that the format gives.
TextReadOptions textReadOptions(const FileFormat& format, const QString& encoding);

// Bytes that are already in memory, read as readTextFile() reads a file.
FileResult<TextFile> decodeText(const QByteArray& bytes, const TextReadOptions& options);

} // namespace chrono_compare
