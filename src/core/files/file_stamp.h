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

#include <optional>

struct stat;

// --- Version ------------------------------------------------------------
// file_stamp.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// What a file looked like when it was read, to see later whether another
// program changed it. The inode is left out: some network file systems give
// a file another one every time.
struct FileStamp
{
    bool exists = false;
    qint64 size = 0;
    qint64 modifiedNanoseconds = 0; // since 1970

    bool operator==(const FileStamp& other) const = default;
};

FileStamp fileStampOf(const struct stat& status);
// Follows symbolic links. Nothing when the file could not be looked at (a lost
// network, no permission): that says neither "changed" nor "deleted".
std::optional<FileStamp> fileStamp(const QString& path);

enum class DiskState { Unchanged, Changed, Deleted, Unknown };
DiskState compareWithDisk(const QString& path, const FileStamp& known);

} // namespace chrono_compare
