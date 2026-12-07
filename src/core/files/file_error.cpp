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

#include "files/file_error.h"

#include <QCoreApplication>

#include <cerrno>
#include <cstring>

// --- Version ------------------------------------------------------------
// file_error.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

class FileErrorText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::FileErrorText)

public:
    static QString of(FileErrorKind kind)
    {
        switch (kind) {
        case FileErrorKind::None:
            return {};
        case FileErrorKind::NotFound:
            return tr("The file or folder does not exist.");
        case FileErrorKind::PermissionDenied:
            return tr("Permission denied.");
        case FileErrorKind::IsAFolder:
            return tr("This is a folder, not a file.");
        case FileErrorKind::NotAFile:
            return tr("This is not a regular file.");
        case FileErrorKind::ReadOnly:
            return tr("The file is read-only.");
        case FileErrorKind::DiskFull:
            return tr("There is not enough space on the disk.");
        case FileErrorKind::InputOutput:
            return tr("The disk reported an error.");
        case FileErrorKind::TooLarge:
            return tr("The file is too large to be opened as text on this computer.");
        case FileErrorKind::Cancelled:
            return tr("Cancelled.");
        case FileErrorKind::ChangedOnDisk:
            return tr("The file was changed on disk by another program.");
        case FileErrorKind::AlreadyExists:
            return tr("A file or folder with this name already exists.");
        case FileErrorKind::SameFile:
            return tr("The source and the target are the same file.");
        case FileErrorKind::FolderNotEmpty:
            return tr("The folder is not empty.");
        case FileErrorKind::UnknownEncoding:
            return tr("The character encoding is not known.");
        case FileErrorKind::UnrepresentableCharacters:
            return tr("The text holds characters that the character encoding cannot hold.");
        case FileErrorKind::BackupFailed:
            return tr("The backup could not be made.");
        case FileErrorKind::TrashFailed:
            return tr("It could not be moved to the trash.");
        case FileErrorKind::Other:
            return tr("Unknown error.");
        }
        return {};
    }
    static QString readOnlyFileSystem() { return tr("The disk is read-only."); }
    static QString nameTooLong() { return tr("The name is too long."); }
    static QString tooManyLinks() { return tr("The symbolic link points back to itself."); }
};

} // namespace

FileError makeFileError(FileErrorKind kind, const QString& path)
{
    return {kind, path, FileErrorText::of(kind)};
}

FileError makeSystemFileError(int systemError, const QString& path)
{
    switch (systemError) {
    case ENOENT:
    case ENOTDIR:
        return makeFileError(FileErrorKind::NotFound, path);
    case EACCES:
    case EPERM:
        return makeFileError(FileErrorKind::PermissionDenied, path);
    case EISDIR:
        return makeFileError(FileErrorKind::IsAFolder, path);
    case ENXIO:
    case ENODEV:
        return makeFileError(FileErrorKind::NotAFile, path);
    case ENOSPC:
    case EDQUOT:
        return makeFileError(FileErrorKind::DiskFull, path);
    case EIO:
        return makeFileError(FileErrorKind::InputOutput, path);
    case EEXIST:
        return makeFileError(FileErrorKind::AlreadyExists, path);
    case ENOTEMPTY:
        return makeFileError(FileErrorKind::FolderNotEmpty, path);
    case EROFS:
        return {FileErrorKind::ReadOnly, path, FileErrorText::readOnlyFileSystem()};
    case ENAMETOOLONG:
        return {FileErrorKind::Other, path, FileErrorText::nameTooLong()};
    case ELOOP:
        return {FileErrorKind::Other, path, FileErrorText::tooManyLinks()};
    default:
        return {FileErrorKind::Other, path, QString::fromLocal8Bit(std::strerror(systemError))};
    }
}

} // namespace chrono_compare
