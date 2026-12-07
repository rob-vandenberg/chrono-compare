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

#include <QDateTime>
#include <QString>
#include <QStringList>

#include <stop_token>

#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// disk_item.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: What lies in an archive
// v0.0.7: Initial release

namespace chrono_compare::operations {

// What is at a path, when it is looked at.
struct DiskItem
{
    bool exists = false;
    struct stat status = {};
    FileError error; // set when it could not be looked at
    bool isInPlace = false; // the path leads into an archive, whether or not something is there

    bool isFolder() const { return exists && S_ISDIR(status.st_mode); }
    bool isLink() const { return exists && S_ISLNK(status.st_mode); }
    bool isRegular() const { return exists && S_ISREG(status.st_mode); }
    qint64 size() const { return isFolder() ? 0 : status.st_size; }
    QDateTime modified() const;
    // The places, not the disk, know what is the same in an archive: there the path tells it.
    bool isSameAs(const DiskItem& other) const
    {
        return !isInPlace && !other.isInPlace && exists && other.exists && status.st_dev == other.status.st_dev && status.st_ino == other.status.st_ino;
    }
};

DiskItem lookAt(const QString& path, bool followLinks = false);

// A file the user may not write to; links have no such protection.
bool isReadOnly(const QString& path);

// Whether the target is the folder itself or lies inside it, however it is reached.
bool isInsideFolder(const QString& target, const DiskItem& folder);

// The names in a folder. A name that is no valid UTF-8 cannot be worked with
// and is counted in unreadableNames.
struct FolderNames
{
    QStringList names;
    qsizetype unreadableNames = 0;
};
FileResult<FolderNames> namesInFolder(const QString& folder, std::stop_token stop);

// The folder, and the missing ones above it.
FileError makeFolder(const QString& path);

FileError setPermissions(const QString& path, quint32 set, quint32 clear, bool followLinks);
timespec systemTime(const QDateTime& time);
FileError setModified(const QString& path, const timespec& time, bool followLinks);

// Renames a file or folder; in an archive too.
FileError renameItem(const QString& source, const QString& target, bool mayReplace);

} // namespace chrono_compare::operations
