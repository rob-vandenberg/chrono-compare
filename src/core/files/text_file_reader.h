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
#include "files/text_encoding.h"
#include "files/text_lines.h"

#include <functional>
#include <stop_token>

// --- Version ------------------------------------------------------------
// text_file_reader.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

struct TextReadOptions
{
    QString encoding;         // empty: detected
    QString fallbackEncoding; // empty: systemFallbackEncoding()
    bool controlZIsEndOfFile = false;
    int charactersPerLineLimit = 0; // 0: none
};

// A text file as it was read; saveTextFile() writes it back byte for byte.
struct TextFile
{
    TextLines lines;
    TextEncoding encoding;
    bool looksBinary = false;
    // Bytes the encoding could not read, kept in the lines (isKeptByte).
    qint64 keptByteCount = 0;
    // Ctrl+Z and what follows it, with TextReadOptions::controlZIsEndOfFile.
    QString textAfterEnd;
    FileStamp stamp;
};

// Not for the GUI thread. progress gets the bytes done and the bytes in all,
// both counted over the two times the file is gone through.
FileResult<TextFile> readTextFile(const QString& path, const TextReadOptions& options,
                                  std::stop_token stop = {},
                                  const std::function<void(qint64, qint64)>& progress = {});

} // namespace chrono_compare
