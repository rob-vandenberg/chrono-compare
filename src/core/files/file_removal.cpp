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

#include "files/file_removal.h"

#include "places/places.h"

#include <QFile>

#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// file_removal.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Deletes what lies in an archive
// v0.0.2: Initial release

namespace chrono_compare {

FileError moveToTrash(const QString& path)
{
    struct stat status;
    if (::lstat(QFile::encodeName(path).constData(), &status) != 0)
        return makeSystemFileError(errno, path);
    QFile file(path);
    if (file.moveToTrash())
        return {};
    FileError error = makeFileError(FileErrorKind::TrashFailed, path);
    if (file.error() != QFileDevice::NoError)
        error.reason += QLatin1Char(' ') + file.errorString();
    return error;
}

FileError deletePermanently(const QString& path)
{
    const QByteArray name = QFile::encodeName(path);
    struct stat status;
    if (::lstat(name.constData(), &status) != 0) {
        const int failure = errno;
        const std::optional<places::PlacePath> inPlace
            = places::mayBeInPlace(failure, path) ? places::find(path) : std::nullopt;
        if (!inPlace)
            return makeSystemFileError(failure, path);
        return places::change(*inPlace, [&](places::PlaceEdit& edit) { return edit.remove(inPlace->inside); });
    }
    const int result = S_ISDIR(status.st_mode) ? ::rmdir(name.constData()) : ::unlink(name.constData());
    return result == 0 ? FileError{} : makeSystemFileError(errno, path);
}

} // namespace chrono_compare
