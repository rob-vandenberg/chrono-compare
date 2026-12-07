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
#include "formats/external_conversion.h"
#include "formats/file_format_list.h"
#include "hex/hex_content.h"

// --- Version ------------------------------------------------------------
// hex_file.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// One file as it was read for a side.
struct HexFile
{
    QString path{};
    HexContent content{};
    FileStamp stamp{};
    std::optional<FileFormat> format{};
    ConvertedFile converted{}; // stays as long as its bytes are shown
    FileError error{};
};

struct HexLoadRequest
{
    QString path{};
    QString formatPath{};    // the file whose name decides when this one has none
    QString formatId{};      // empty: detected
    FileFormatList formats{};
    qint64 memoryLimit = 0;  // bytes; a file up to this size is read as a whole
};

// Not for the GUI thread, both.
HexFile loadHexFile(const HexLoadRequest& request, std::stop_token stop = {});

struct HexSaveRequest
{
    QString path{};
    HexContent content{};
    std::optional<FileFormat> format{};
    std::optional<FileStamp> expected{}; // the file as it was read; not there: it may look otherwise
    bool replaceReadOnly = false;
    BackupSettings backup{};
    qint64 memoryLimit = 0;
};

struct HexSaved
{
    FileError error{};
    FileStamp stamp{};
    std::optional<HexContent> content{}; // the same bytes, in the file just written
};

// The old file is replaced in one step once the new one is whole.
HexSaved saveHexFile(const HexSaveRequest& request, std::stop_token stop = {});

} // namespace chrono_compare
