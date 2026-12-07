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

#include "operations/disk_item.h"

#include "files/atomic_file_writer.h"
#include "places/places.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>

#include <cerrno>
#include <memory>

#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// disk_item.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Links on remote services
// v0.2.31: What lies in an archive
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

class DiskItemText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::operations::DiskItemText)

public:
    static QString linkPermissions() { return tr("A symbolic link has no permissions of its own."); }
};

struct FolderCloser
{
    void operator()(DIR* folder) const { ::closedir(folder); }
};

mode_t typeOf(places::ItemType type)
{
    switch (type) {
    case places::ItemType::Folder:
        return S_IFDIR;
    case places::ItemType::Link:
        return S_IFLNK;
    case places::ItemType::Other:
        return S_IFCHR;
    case places::ItemType::File:
        break;
    }
    return S_IFREG;
}

DiskItem itemInPlace(const places::PlacePath& path, bool followLinks)
{
    DiskItem item;
    item.isInPlace = true;
    const FileResult<places::PlaceItem> found = places::look(path, {}, followLinks);
    if (!found.ok()) {
        if (found.error.kind != FileErrorKind::NotFound)
            item.error = found.error;
        return item;
    }
    item.exists = true;
    item.status.st_mode = typeOf(found.value->type) | found.value->permissions;
    item.status.st_size = found.value->size;
    item.status.st_mtim = systemTime(QDateTime::fromMSecsSinceEpoch(found.value->modified));
    return item;
}

// Where a path leads into when the disk could not tell; failure is its errno.
std::optional<places::PlacePath> placeOf(int failure, const QString& path, bool asFolder = false)
{
    return places::mayBeInPlace(failure, path) ? places::find(path, asFolder) : std::nullopt;
}

} // namespace

QDateTime DiskItem::modified() const
{
    return exists ? QDateTime::fromMSecsSinceEpoch(qint64(status.st_mtim.tv_sec) * 1000
                                                   + status.st_mtim.tv_nsec / 1'000'000)
                  : QDateTime();
}

DiskItem lookAt(const QString& path, bool followLinks)
{
    DiskItem item;
    const QByteArray name = QFile::encodeName(path);
    if (::fstatat(AT_FDCWD, name.constData(), &item.status, followLinks ? 0 : AT_SYMLINK_NOFOLLOW) == 0) {
        item.exists = true;
        return item;
    }
    const int failure = errno;
    if (const std::optional<places::PlacePath> place = placeOf(failure, path))
        return itemInPlace(*place, followLinks);
    errno = failure;
    // A link that leads nowhere is still there itself.
    if (errno == ENOENT && followLinks && ::lstat(name.constData(), &item.status) == 0)
        item.exists = true;
    else if (errno != ENOENT && errno != ENOTDIR)
        item.error = makeSystemFileError(errno, path);
    return item;
}

bool isReadOnly(const QString& path)
{
    const QByteArray name = QFile::encodeName(path);
    struct stat status;
    return ::lstat(name.constData(), &status) == 0 && S_ISREG(status.st_mode)
        && ::faccessat(AT_FDCWD, name.constData(), W_OK, AT_EACCESS) != 0;
}

bool isInsideFolder(const QString& target, const DiskItem& folder)
{
    if (folder.isInPlace || lookAt(target).isInPlace)
        return false; // the planner compares the paths
    QString path = QFileInfo(target).absoluteFilePath();
    // Where the target, or the nearest folder above it that is there, really is.
    while (path != QLatin1String("/") && !lookAt(path, true).exists)
        path = QFileInfo(path).path();
    path = QFileInfo(path).canonicalFilePath();
    while (!path.isEmpty()) {
        if (lookAt(path).isSameAs(folder))
            return true;
        if (path == QLatin1String("/"))
            break;
        path = QFileInfo(path).path();
    }
    return false;
}

FileResult<FolderNames> namesInFolder(const QString& folder, std::stop_token stop)
{
    const std::unique_ptr<DIR, FolderCloser> opened(::opendir(QFile::encodeName(folder).constData()));
    if (!opened) {
        const int failure = errno;
        const std::optional<places::PlacePath> place = placeOf(failure, folder, true);
        if (!place)
            return makeSystemFileError(failure, folder);
        const FileResult<std::vector<places::PlaceItem>> items
            = places::list(*place, [&stop] { return stop.stop_requested(); });
        if (!items.ok())
            return items.error;
        FolderNames names;
        for (const places::PlaceItem& item : *items.value)
            names.names.append(item.name);
        names.names.sort();
        return names;
    }
    FolderNames result;
    for (;;) {
        if (stop.stop_requested())
            return makeFileError(FileErrorKind::Cancelled, folder);
        errno = 0;
        const dirent* entry = ::readdir(opened.get());
        if (!entry) {
            if (errno != 0)
                return makeSystemFileError(errno, folder);
            break;
        }
        const QByteArray raw(entry->d_name);
        if (raw == "." || raw == "..")
            continue;
        const QString name = QFile::decodeName(raw);
        if (QFile::encodeName(name) == raw)
            result.names.append(name);
        else
            ++result.unreadableNames;
    }
    result.names.sort();
    return result;
}

FileError makeFolder(const QString& path)
{
    if (::mkdir(QFile::encodeName(path).constData(), 0777) == 0)
        return {};
    const int failure = errno;
    if (const std::optional<places::PlacePath> place = placeOf(failure, path)) {
        return places::change(*place, [&](places::PlaceEdit& edit) { return edit.makeFolder(place->inside); });
    }
    errno = failure;
    if (errno == ENOENT) {
        const QString parent = QFileInfo(path).path();
        if (parent != path && !lookAt(parent, true).exists) {
            if (FileError error = makeFolder(parent); !error.ok())
                return error;
            return ::mkdir(QFile::encodeName(path).constData(), 0777) == 0 ? FileError{}
                                                                          : makeSystemFileError(errno, path);
        }
        errno = ENOENT;
    }
    return makeSystemFileError(errno, path);
}

FileError setPermissions(const QString& path, quint32 set, quint32 clear, bool followLinks)
{
    const DiskItem item = lookAt(path, followLinks);
    if (!item.exists)
        return item.error.ok() ? makeFileError(FileErrorKind::NotFound, path) : item.error;
    if (item.isLink())
        return {FileErrorKind::Other, path, DiskItemText::linkPermissions()};
    if (item.isInPlace) {
        const std::optional<places::PlacePath> place = places::find(path);
        return places::change(*place, [&](places::PlaceEdit& edit) {
            return edit.setPermissions(place->inside, ((item.status.st_mode & 07777) | set) & ~clear);
        });
    }
    const mode_t mode = ((item.status.st_mode & 07777) | set) & ~mode_t(clear);
    return ::chmod(QFile::encodeName(path).constData(), mode) == 0 ? FileError{} : makeSystemFileError(errno, path);
}

FileError setModified(const QString& path, const timespec& time, bool followLinks)
{
    const timespec times[2] = {{0, UTIME_OMIT}, time};
    const int flags = followLinks ? 0 : AT_SYMLINK_NOFOLLOW;
    if (::utimensat(AT_FDCWD, QFile::encodeName(path).constData(), times, flags) == 0)
        return {};
    const int failure = errno;
    if (const std::optional<places::PlacePath> place = placeOf(failure, path)) {
        return places::change(*place, [&](places::PlaceEdit& edit) {
            return edit.setModified(place->inside, qint64(time.tv_sec) * 1000 + time.tv_nsec / 1'000'000);
        });
    }
    return makeSystemFileError(failure, path);
}

FileError renameItem(const QString& source, const QString& target, bool mayReplace)
{
    const QByteArray to = QFile::encodeName(target);
    if (renameInPlace(QFile::encodeName(source), to, mayReplace)) {
        flushFolderOf(to);
        return {};
    }
    const int failure = errno;
    const std::optional<places::PlacePath> place = placeOf(failure, source);
    const std::optional<places::PlacePath> there = place ? places::find(target) : std::nullopt;
    if (!there || there->container != place->container)
        return makeSystemFileError(failure, target);
    return places::change(*place, [&](places::PlaceEdit& edit) {
        return edit.rename(place->inside, there->inside, mayReplace);
    });
}

timespec systemTime(const QDateTime& time)
{
    const qint64 milliseconds = time.toMSecsSinceEpoch();
    const qint64 seconds = milliseconds >= 0 ? milliseconds / 1000 : (milliseconds - 999) / 1000;
    return {time_t(seconds), long(milliseconds - seconds * 1000) * 1'000'000};
}

} // namespace chrono_compare::operations
