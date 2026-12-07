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

#include "files/atomic_file_writer.h"

#include "places/places.h"
#include "places/staging.h"

#include <QDateTime>
#include <QFile>
#include <QRandomGenerator>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <utility>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// atomic_file_writer.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: The reason why a remote file cannot be looked at
// v0.2.31: Writes into archives
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr const char* accessListName = "system.posix_acl_access";

QByteArray folderOf(const QByteArray& encodedPath)
{
    const qsizetype slash = encodedPath.lastIndexOf('/');
    return slash < 0 ? QByteArray(".") : encodedPath.first(std::max<qsizetype>(slash, 1));
}

// The access list and the user's own attributes, as far as the file system has them.
void copyExtendedAttributes(const QByteArray& from, int to)
{
    // A list inherited from the folder must not stay when the old file had none.
    ::fremovexattr(to, accessListName);
    const ssize_t listSize = ::listxattr(from.constData(), nullptr, 0);
    if (listSize <= 0)
        return;
    QByteArray names(listSize, '\0');
    names.resize(std::max<ssize_t>(0, ::listxattr(from.constData(), names.data(), size_t(names.size()))));
    for (const QByteArray& name : names.split('\0')) {
        if (name.isEmpty() || (!name.startsWith("user.") && name != accessListName && name != "security.selinux"))
            continue;
        const ssize_t size = ::getxattr(from.constData(), name.constData(), nullptr, 0);
        if (size < 0)
            continue;
        QByteArray value(size, '\0');
        const ssize_t got = ::getxattr(from.constData(), name.constData(), value.data(), size_t(size));
        if (got >= 0)
            ::fsetxattr(to, name.constData(), value.constData(), size_t(got), 0);
    }
}

} // namespace

FileResult<QString> resolveSymbolicLinks(const QString& path)
{
    QByteArray current = QFile::encodeName(path);
    for (int step = 0; step < 40; ++step) {
        struct stat status;
        if (::lstat(current.constData(), &status) != 0) {
            if (errno == ENOENT)
                return QFile::decodeName(current);
            return makeSystemFileError(errno, path);
        }
        if (!S_ISLNK(status.st_mode))
            return QFile::decodeName(current);
        QByteArray link(PATH_MAX, '\0');
        const ssize_t length = ::readlink(current.constData(), link.data(), size_t(link.size()));
        if (length < 0)
            return makeSystemFileError(errno, path);
        link.truncate(length);
        current = link.startsWith('/') ? link : folderOf(current) + '/' + link;
    }
    return makeSystemFileError(ELOOP, path);
}

void flushFolderOf(const QByteArray& encodedPath)
{
    const FileDescriptor folder(::open(folderOf(encodedPath).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (folder.valid())
        ::fsync(folder.get());
}

QByteArray temporaryNameBeside(const QByteArray& encodedPath)
{
    return folderOf(encodedPath) + "/.chrono-compare-"
        + QByteArray::number(QRandomGenerator::system()->generate64(), 36) + ".tmp";
}

bool renameInPlace(const QByteArray& from, const QByteArray& to, bool mayReplace)
{
    if (mayReplace)
        return ::rename(from.constData(), to.constData()) == 0;
    if (::renameat2(AT_FDCWD, from.constData(), AT_FDCWD, to.constData(), RENAME_NOREPLACE) == 0)
        return true;
    if (errno != EINVAL && errno != ENOSYS && errno != ENOTSUP)
        return false;
    // A file system that cannot do it in one step.
    struct stat status;
    if (::lstat(to.constData(), &status) == 0) {
        errno = EEXIST;
        return false;
    }
    return ::rename(from.constData(), to.constData()) == 0;
}

AtomicFileWriter::~AtomicFileWriter()
{
    discard();
}

void AtomicFileWriter::discard()
{
    m_descriptor.close();
    if (!m_temporary.isEmpty())
        ::unlink(m_temporary.constData());
    m_temporary.clear();
    m_staged = {};
}

QString AtomicFileWriter::temporaryFile() const
{
    return isInPlace() ? m_staged.path : QFile::decodeName(m_temporary);
}

FileError AtomicFileWriter::openInPlace()
{
    m_target = m_path;
    const FileResult<places::PlaceItem> old = places::look(*places::find(m_path));
    m_targetExists = old.ok();
    if (!old.ok() && old.error.kind != FileErrorKind::NotFound)
        return old.error;
    if (old.ok() && old.value->isFolder())
        return makeFileError(FileErrorKind::IsAFolder, m_path);
    FileResult<places::LocalCopy> staged = places::makeStagedFile();
    if (!staged.ok())
        return staged.error;
    m_staged = *staged.value;
    m_descriptor = FileDescriptor(::open(QFile::encodeName(m_staged.path).constData(), O_WRONLY | O_CLOEXEC));
    return m_descriptor.valid() ? FileError{} : makeSystemFileError(errno, m_path);
}

FileError AtomicFileWriter::commitInPlace(const CommitOptions& options)
{
    const int failure = m_descriptor.close();
    const places::LocalCopy content = std::exchange(m_staged, {});
    if (failure)
        return makeSystemFileError(failure, m_path);
    const std::optional<places::PlacePath> place = places::find(m_path);
    const std::optional<FileStamp> now = fileStamp(m_path);
    if (!place || !now) {
        const FileResult<places::PlaceItem> item
            = place ? places::look(*place) : FileResult<places::PlaceItem>(FileError{});
        return item.ok() || item.error.ok() ? makeSystemFileError(EIO, m_path) : item.error;
    }
    if (options.expected && now->exists && *now != *options.expected)
        return makeFileError(FileErrorKind::ChangedOnDisk, m_path);
    if (!options.mayReplace && now->exists)
        return makeFileError(FileErrorKind::AlreadyExists, m_path);
    if (now->exists && options.beforeReplace) {
        if (FileError error = options.beforeReplace(m_target); !error.ok())
            return error;
    }
    places::PlaceItem item;
    if (const FileResult<places::PlaceItem> old = places::look(*place); old.ok())
        item = *old.value;
    else
        item.permissions = 0644;
    item.linkTarget.clear();
    item.modified = QDateTime::currentMSecsSinceEpoch();
    if (!m_options.copyAttributesFrom.isEmpty()) {
        struct stat model;
        const std::optional<places::PlacePath> from = places::find(m_options.copyAttributesFrom);
        if (::stat(QFile::encodeName(m_options.copyAttributesFrom).constData(), &model) == 0) {
            item.permissions = model.st_mode & 0777;
            if (m_options.copyTimestamp)
                item.modified = qint64(model.st_mtim.tv_sec) * 1000 + model.st_mtim.tv_nsec / 1'000'000;
        } else if (const FileResult<places::PlaceItem> source
                   = from ? places::look(*from) : FileResult<places::PlaceItem>(FileError{});
                   source.ok()) {
            item.permissions = source.value->permissions & 0777;
            if (m_options.copyTimestamp)
                item.modified = source.value->modified;
        }
    }
    FileError error = places::change(
        *place, [&](places::PlaceEdit& edit) { return edit.put(place->inside, content, item); });
    if (error.ok())
        m_writtenStamp = fileStamp(m_path).value_or(FileStamp{});
    return error;
}

FileError AtomicFileWriter::open(const QString& path, const Options& options)
{
    discard();
    m_path = path;
    m_options = options;
    if (places::mayBeInPlace(0, path) && places::find(path))
        return openInPlace();
    FileResult<QString> resolved = resolveSymbolicLinks(path);
    if (!resolved.ok())
        return places::find(path) ? openInPlace() : resolved.error;
    m_target = *resolved.value;
    m_encodedTarget = QFile::encodeName(m_target);

    struct stat status;
    m_targetExists = ::stat(m_encodedTarget.constData(), &status) == 0;
    if (!m_targetExists && errno != ENOENT)
        return makeSystemFileError(errno, path);
    if (m_targetExists) {
        if (S_ISDIR(status.st_mode))
            return makeFileError(FileErrorKind::IsAFolder, path);
        if (!S_ISREG(status.st_mode))
            return makeFileError(FileErrorKind::NotAFile, path);
        // Replacing would get around the protection that writing into the file respects.
        if (!options.replaceReadOnly
            && ::faccessat(AT_FDCWD, m_encodedTarget.constData(), W_OK, AT_EACCESS) != 0)
            return errno == EROFS ? makeSystemFileError(errno, path)
                                  : makeFileError(FileErrorKind::ReadOnly, path);
    }

    // Private until it has its final permissions; a new file gets the usual ones.
    const bool isPrivate = m_targetExists || !options.copyAttributesFrom.isEmpty();
    for (int attempt = 0; attempt < 10 && !m_descriptor.valid(); ++attempt) {
        const QByteArray name = temporaryNameBeside(m_encodedTarget);
        m_descriptor = FileDescriptor(
            ::open(name.constData(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, isPrivate ? 0600 : 0666));
        if (m_descriptor.valid())
            m_temporary = name;
        else if (errno != EEXIST)
            return makeSystemFileError(errno, path);
    }
    return m_descriptor.valid() ? FileError{} : makeSystemFileError(EEXIST, path);
}

FileError AtomicFileWriter::write(const QByteArray& bytes)
{
    if (const int failure = writeFully(m_descriptor.get(), bytes.constData(), bytes.size())) {
        discard();
        return makeSystemFileError(failure, m_path);
    }
    return {};
}

void AtomicFileWriter::takeOverAttributes()
{
    // As far as possible: not every file system and not every user can.
    const int descriptor = m_descriptor.get();
    struct stat old;
    const bool hasOld = m_targetExists && ::stat(m_encodedTarget.constData(), &old) == 0;
    bool ownerKept = false;
    bool groupKept = false;
    if (hasOld) {
        ownerKept = ::fchown(descriptor, old.st_uid, gid_t(-1)) == 0;
        groupKept = ::fchown(descriptor, uid_t(-1), old.st_gid) == 0;
    }

    const bool isCopy = !m_options.copyAttributesFrom.isEmpty();
    const QByteArray from = isCopy ? QFile::encodeName(m_options.copyAttributesFrom) : m_encodedTarget;
    struct stat model;
    if (!isCopy && !hasOld)
        return;
    if (::stat(from.constData(), &model) != 0) {
        // Out of an archive: it knows no more than this.
        const std::optional<places::PlacePath> inPlace = isCopy ? places::find(m_options.copyAttributesFrom)
                                                                : std::nullopt;
        if (!inPlace)
            return;
        const FileResult<places::PlaceItem> item = places::look(*inPlace);
        if (!item.ok())
            return;
        ::fchmod(descriptor, (item.value->permissions & 0777) | 0600);
        if (m_options.copyTimestamp) {
            const qint64 seconds = item.value->modified >= 0 ? item.value->modified / 1000
                                                             : (item.value->modified - 999) / 1000;
            const timespec time{time_t(seconds), long(item.value->modified - seconds * 1000) * 1'000'000};
            const timespec times[2] = {time, time};
            ::futimens(descriptor, times);
        }
        return;
    }
    copyExtendedAttributes(from, descriptor);
    mode_t mode = model.st_mode & 0777;
    if (!isCopy && ownerKept && groupKept)
        mode = model.st_mode & 07777;
    // Another group must not get the rights that the lost one had.
    if (!isCopy && !groupKept)
        mode &= ~mode_t(070) | ((mode & 07) << 3);
    ::fchmod(descriptor, mode);
    if (isCopy && m_options.copyTimestamp) {
        const timespec times[2] = {model.st_atim, model.st_mtim};
        ::futimens(descriptor, times);
    }
}

FileError AtomicFileWriter::commit(const CommitOptions& options)
{
    const auto fail = [this](FileError error) {
        discard();
        return error;
    };
    if (isInPlace())
        return commitInPlace(options);
    takeOverAttributes();
    if (::fsync(m_descriptor.get()) != 0 && errno != EINVAL && errno != ENOTSUP && errno != ENOSYS)
        return fail(makeSystemFileError(errno, m_path));
    struct stat status;
    if (::fstat(m_descriptor.get(), &status) != 0)
        return fail(makeSystemFileError(errno, m_path));
    if (const int failure = m_descriptor.close())
        return fail(makeSystemFileError(failure, m_path));

    const std::optional<FileStamp> now = fileStamp(m_target);
    if (!now)
        return fail(makeSystemFileError(EIO, m_path));
    // A file that another program deleted is simply written again: nothing is lost.
    if (options.expected && now->exists && *now != *options.expected)
        return fail(makeFileError(FileErrorKind::ChangedOnDisk, m_path));
    if (!options.mayReplace && now->exists)
        return fail(makeFileError(FileErrorKind::AlreadyExists, m_path));
    if (now->exists && options.beforeReplace) {
        if (FileError error = options.beforeReplace(m_target); !error.ok())
            return fail(error);
    }
    // Nothing was there a moment ago: what appears in between is not replaced either.
    const bool mayReplace = options.mayReplace && (now->exists || m_targetExists);
    if (!renameInPlace(m_temporary, m_encodedTarget, mayReplace))
        return fail(makeSystemFileError(errno, m_path));
    m_temporary.clear();
    flushFolderOf(m_encodedTarget);
    m_writtenStamp = fileStampOf(status);
    return {};
}

} // namespace chrono_compare
