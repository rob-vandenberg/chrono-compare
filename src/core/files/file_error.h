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
#include <utility>

// --- Version ------------------------------------------------------------
// file_error.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// What went wrong with a file. Errors are values: reading and writing never raise.
enum class FileErrorKind {
    None,
    NotFound,
    PermissionDenied,
    IsAFolder,
    NotAFile,
    ReadOnly,
    DiskFull,
    InputOutput,
    TooLarge,
    Cancelled,
    ChangedOnDisk,
    AlreadyExists,
    SameFile,
    FolderNotEmpty,
    UnknownEncoding,
    UnrepresentableCharacters,
    BackupFailed,
    TrashFailed,
    Other,
};

struct FileError
{
    FileErrorKind kind = FileErrorKind::None;
    QString path;
    QString reason; // readable and translated, without the path

    bool ok() const { return kind == FileErrorKind::None; }
};

FileError makeFileError(FileErrorKind kind, const QString& path);
// systemError is an errno value.
FileError makeSystemFileError(int systemError, const QString& path);

// A value, or the reason why there is none.
template <typename Value>
struct FileResult
{
    std::optional<Value> value;
    FileError error;

    FileResult(Value content) : value(std::move(content)) {}
    FileResult(FileError failure) : error(std::move(failure)) {}
    bool ok() const { return value.has_value(); }
};

} // namespace chrono_compare
