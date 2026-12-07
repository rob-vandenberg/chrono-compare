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

#include "files/backup.h"
#include "files/file_error.h"
#include "files/file_stamp.h"
#include "files/text_encoding.h"
#include "files/text_lines.h"

#include <optional>
#include <stop_token>
#include <vector>

// --- Version ------------------------------------------------------------
// text_file_writer.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

struct TextSaveOptions
{
    TextEncoding encoding;
    // The encoding the text was read with: its unread bytes (isKeptByte) are
    // written back unchanged when the text is saved with that same encoding.
    QString encodingWhenRead;
    QString textAfterEnd; // TextFile::textAfterEnd
    // The person agreed: what the encoding cannot hold becomes a question mark.
    bool replaceUnrepresentable = false;
    bool replaceReadOnly = false;
    bool trimTrailingWhitespace = false;
    int leadingSpacesToTabStop = 0; // 0: leading spaces stay
    // The file as it was read (TextFile::stamp, a default FileStamp for a file that
    // was not there). Nothing is replaced when it changed since; empty: not checked.
    std::optional<FileStamp> expected;
    BackupSettings backup;
};

struct UnrepresentableCharacter
{
    qsizetype line = 0;   // counted from 0
    qsizetype column = 0; // in UTF-16 units, counted from 0
    char32_t character = 0;
};

struct TextSaveResult
{
    FileError error; // when it is not ok, the file on the disk is untouched
    // Filled with FileErrorKind::UnrepresentableCharacters; the list holds the first thousand.
    qint64 unrepresentableCount = 0;
    std::vector<UnrepresentableCharacter> unrepresentable;
    FileStamp stamp; // of the saved file
    // False when trimming or tabs changed the text: what was saved is savedLines then.
    bool linesUnchanged = true;
    TextLines savedLines;

    bool ok() const { return error.ok(); }
};

// Not for the GUI thread.
TextSaveResult saveTextFile(const QString& path, const TextLines& lines, const TextSaveOptions& options,
                            std::stop_token stop = {});

} // namespace chrono_compare
