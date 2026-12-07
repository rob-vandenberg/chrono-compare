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

#include "local_folder_source.h"

#include "files/file_error.h"
#include "places/places.h"
#include "remote/remote_address.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>

#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// local_folder_source.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Links on remote services
// v0.2.31: Archives as folders
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

QString reason(int number)
{
    return qt_error_string(number);
}

struct FolderCloser
{
    void operator()(DIR *folder) const { ::closedir(folder); }
};

// The names are looked up once per listing: a name service may be slow.
class AccountNames
{
public:
    QString user(uid_t id)
    {
        const auto found = users_.constFind(id);
        if (found != users_.cend())
            return *found;
        struct passwd record{};
        struct passwd *result = nullptr;
        std::vector<char> buffer(16384);
        ::getpwuid_r(id, &record, buffer.data(), buffer.size(), &result);
        return *users_.insert(id, result ? QString::fromLocal8Bit(result->pw_name) : QString::number(id));
    }

    QString group(gid_t id)
    {
        const auto found = groups_.constFind(id);
        if (found != groups_.cend())
            return *found;
        struct group record{};
        struct group *result = nullptr;
        std::vector<char> buffer(65536);
        ::getgrgid_r(id, &record, buffer.data(), buffer.size(), &result);
        return *groups_.insert(id, result ? QString::fromLocal8Bit(result->gr_name) : QString::number(id));
    }

private:
    QHash<uid_t, QString> users_;
    QHash<gid_t, QString> groups_;
};

EntryType typeOf(mode_t mode)
{
    switch (mode & S_IFMT) {
    case S_IFDIR:
        return EntryType::Folder;
    case S_IFLNK:
        return EntryType::SymbolicLink;
    case S_IFIFO:
        return EntryType::Fifo;
    case S_IFSOCK:
        return EntryType::Socket;
    case S_IFBLK:
        return EntryType::BlockDevice;
    case S_IFCHR:
        return EntryType::CharacterDevice;
    default:
        return EntryType::File;
    }
}

QByteArray linkTarget(int folder, const char *name)
{
    QByteArray target(4096, Qt::Uninitialized);
    const ssize_t length = ::readlinkat(folder, name, target.data(), static_cast<std::size_t>(target.size()));
    return length < 0 ? QByteArray() : target.left(length);
}

EntryType typeOf(places::ItemType type)
{
    switch (type) {
    case places::ItemType::Folder:
        return EntryType::Folder;
    case places::ItemType::Link:
        return EntryType::SymbolicLink;
    case places::ItemType::Other:
        return EntryType::CharacterDevice;
    case places::ItemType::File:
        break;
    }
    return EntryType::File;
}

// A folder in a place; links in an archive are never followed.
FolderListing listInPlace(const places::PlacePath &path, bool followLinks, const JobToken &token)
{
    FolderListing listing;
    FileResult<std::vector<places::PlaceItem>> items
        = places::list(path, [&token] { return token.isCancelled(); });
    if (!items.ok()) {
        listing.error = items.error.reason;
        return listing;
    }
    const FileResult<std::shared_ptr<places::Place>> place = places::open(path.container);
    const bool hasContents = !place.ok() || (*place.value)->abilities().hasContents;
    listing.entries.reserve(items.value->size());
    for (places::PlaceItem &item : *items.value) {
        if (item.type == places::ItemType::Link && followLinks) {
            const FileResult<places::PlaceItem> target
                = places::look({path.container, remote::joined(path.inside, item.name)},
                               [&token] { return token.isCancelled(); }, true);
            // A link that leads nowhere is shown as the link itself.
            if (target.ok() && target.value->type != places::ItemType::Link) {
                const QString name = item.name;
                item = *target.value;
                item.name = name;
            }
        }
        FolderEntry entry;
        entry.name = item.name;
        entry.type = typeOf(item.type);
        entry.size = item.size;
        entry.modified = item.modified;
        entry.mode = item.permissions;
        entry.owner = item.owner;
        entry.group = item.group;
        entry.linkTarget = item.linkTarget;
        entry.isLink = item.type == places::ItemType::Link;
        entry.crc = item.crc;
        entry.hasContents = hasContents;
        listing.entries.push_back(std::move(entry));
    }
    return listing;
}

} // namespace

LocalFolderSource::LocalFolderSource(const QString &path)
    : path_(path)
    , base_(QFile::encodeName(path))
{
}

QByteArray LocalFolderSource::absolute(const QByteArray &relative) const
{
    return relative.isEmpty() ? base_ : base_ + '/' + relative;
}

FolderListing LocalFolderSource::list(const QByteArray &folder, bool followLinks, const JobToken &token) const
{
    FolderListing listing;
    const std::unique_ptr<DIR, FolderCloser> handle(::opendir(absolute(folder).constData()));
    if (!handle) {
        const int failure = errno;
        const QString path = QFile::decodeName(absolute(folder));
        if (places::mayBeInPlace(failure, path)) {
            if (const std::optional<places::PlacePath> place
                = places::find(path, true, [&token] { return token.isCancelled(); }))
                return listInPlace(*place, followLinks, token);
        }
        listing.error = reason(failure);
        return listing;
    }
    const int descriptor = ::dirfd(handle.get());
    struct stat own{};
    if (::fstat(descriptor, &own) == 0)
        listing.identity = {own.st_dev, own.st_ino};

    AccountNames accounts;
    while (token.mayContinue()) {
        errno = 0;
        const dirent *item = ::readdir(handle.get());
        if (!item) {
            if (errno != 0)
                listing.error = reason(errno);
            return listing;
        }
        const char *name = item->d_name;
        if (std::strcmp(name, ".") == 0 || std::strcmp(name, "..") == 0)
            continue;

        FolderEntry entry;
        entry.name = QString::fromUtf8(name);
        if (entry.name.toUtf8() != name)
            entry.rawName = name;
        struct stat status{};
        if (::fstatat(descriptor, name, &status, AT_SYMLINK_NOFOLLOW) != 0) {
            if (errno == ENOENT)
                continue; // removed since the folder was read
            entry.error = reason(errno);
            entry.type = item->d_type == DT_DIR ? EntryType::Folder : EntryType::File;
            listing.entries.push_back(std::move(entry));
            continue;
        }
        if (S_ISLNK(status.st_mode)) {
            entry.isLink = true;
            entry.linkTarget = linkTarget(descriptor, name);
            struct stat target{};
            // A link that leads nowhere is shown as the link itself.
            if (followLinks && ::fstatat(descriptor, name, &target, 0) == 0) {
                status = target;
                entry.linkTarget.clear();
            }
        }
        entry.type = typeOf(status.st_mode);
        entry.size = entry.isFolder() ? 0 : status.st_size;
        entry.modified = qint64(status.st_mtim.tv_sec) * 1000 + status.st_mtim.tv_nsec / 1000000;
        entry.mode = status.st_mode;
        entry.ownerId = status.st_uid;
        entry.groupId = status.st_gid;
        entry.owner = accounts.user(status.st_uid);
        entry.group = accounts.group(status.st_gid);
        entry.identity = {status.st_dev, status.st_ino};
        listing.entries.push_back(std::move(entry));
    }
    listing.error = QCoreApplication::translate("chrono_compare::folders", "Stopped");
    return listing;
}

std::unique_ptr<QIODevice> LocalFolderSource::open(const QByteArray &path, QString *error) const
{
    // Not blocking: a pipe put in the place of a file must not hold the job.
    const int descriptor = ::open(absolute(path).constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOCTTY);
    if (descriptor < 0) {
        const int failure = errno;
        const QString name = QFile::decodeName(absolute(path));
        if (places::mayBeInPlace(failure, name)) {
            if (const std::optional<places::PlacePath> place = places::find(name)) {
                FileError problem;
                std::unique_ptr<QIODevice> file = places::openFile(*place, {}, &problem);
                *error = problem.reason;
                return file;
            }
        }
        *error = reason(failure);
        return nullptr;
    }
    struct stat status{};
    if (::fstat(descriptor, &status) != 0 || !S_ISREG(status.st_mode)) {
        ::close(descriptor);
        *error = QCoreApplication::translate("chrono_compare::folders", "Not a regular file");
        return nullptr;
    }
    auto file = std::make_unique<QFile>();
    if (!file->open(descriptor, QIODevice::ReadOnly | QIODevice::Unbuffered, QFileDevice::AutoCloseHandle)) {
        ::close(descriptor);
        *error = file->errorString();
        return nullptr;
    }
    return file;
}

} // namespace chrono_compare::folders
