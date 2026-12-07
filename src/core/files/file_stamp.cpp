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

#include "files/file_stamp.h"

#include "places/places.h"

#include <QFile>

#include <cerrno>
#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// file_stamp.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Looks into archives
// v0.0.2: Initial release

namespace chrono_compare {

FileStamp fileStampOf(const struct stat& status)
{
    return {true, status.st_size, qint64(status.st_mtim.tv_sec) * 1'000'000'000 + status.st_mtim.tv_nsec};
}

std::optional<FileStamp> fileStamp(const QString& path)
{
    struct stat status;
    if (::stat(QFile::encodeName(path).constData(), &status) == 0)
        return fileStampOf(status);
    const int failure = errno;
    if (places::mayBeInPlace(failure, path)) {
        if (const std::optional<places::PlacePath> inPlace = places::find(path)) {
            const FileResult<places::PlaceItem> item = places::look(*inPlace);
            if (item.ok())
                return FileStamp{true, item.value->size, item.value->modified * 1'000'000};
            return item.error.kind == FileErrorKind::NotFound ? std::optional(FileStamp{}) : std::nullopt;
        }
    }
    if (failure == ENOENT || failure == ENOTDIR)
        return FileStamp{};
    return std::nullopt;
}

DiskState compareWithDisk(const QString& path, const FileStamp& known)
{
    const std::optional<FileStamp> now = fileStamp(path);
    if (!now)
        return DiskState::Unknown;
    if (*now == known)
        return DiskState::Unchanged;
    return now->exists ? DiskState::Changed : DiskState::Deleted;
}

} // namespace chrono_compare
