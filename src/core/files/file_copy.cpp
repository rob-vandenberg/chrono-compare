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

#include "files/file_copy.h"

#include "files/atomic_file_writer.h"
#include "files/block_reader.h"

#include <QFile>

#include <cerrno>
#include <climits>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// file_copy.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: A file is the same as itself also in an archive
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 blockSize = 1024 * 1024;

bool isSameEntry(const QByteArray& first, const QByteArray& second, bool followLinks)
{
    const int flags = followLinks ? 0 : AT_SYMLINK_NOFOLLOW;
    struct stat a;
    struct stat b;
    return ::fstatat(AT_FDCWD, first.constData(), &a, flags) == 0
        && ::fstatat(AT_FDCWD, second.constData(), &b, flags) == 0 && a.st_dev == b.st_dev
        && a.st_ino == b.st_ino;
}

FileError copyLink(const QString& source, const QString& target, const FileCopyOptions& options,
                   std::stop_token stop)
{
    const QByteArray from = QFile::encodeName(source);
    const QByteArray to = QFile::encodeName(target);
    if (isSameEntry(from, to, false))
        return makeFileError(FileErrorKind::SameFile, target);
    QByteArray content(PATH_MAX, '\0');
    const ssize_t length = ::readlink(from.constData(), content.data(), size_t(content.size()));
    if (length < 0)
        return makeSystemFileError(errno, source);
    content.truncate(length);

    struct stat status;
    const bool exists = ::lstat(to.constData(), &status) == 0;
    if (exists && S_ISDIR(status.st_mode))
        return makeFileError(FileErrorKind::IsAFolder, target);
    if (exists && !options.overwrite)
        return makeFileError(FileErrorKind::AlreadyExists, target);
    if (exists && S_ISREG(status.st_mode)) {
        if (!options.replaceReadOnly && ::faccessat(AT_FDCWD, to.constData(), W_OK, AT_EACCESS) != 0)
            return makeFileError(FileErrorKind::ReadOnly, target);
        if (FileError error = makeBackup(target, options.backup, BackupOccasion::Copy, stop); !error.ok())
            return error;
    }

    const QByteArray temporary = temporaryNameBeside(to);
    if (::symlink(content.constData(), temporary.constData()) != 0)
        return makeSystemFileError(errno, target);
    if (options.keepTimestamp && ::lstat(from.constData(), &status) == 0) {
        const timespec times[2] = {status.st_atim, status.st_mtim};
        ::utimensat(AT_FDCWD, temporary.constData(), times, AT_SYMLINK_NOFOLLOW);
    }
    if (!renameInPlace(temporary, to, options.overwrite && exists)) {
        const int failure = errno;
        ::unlink(temporary.constData());
        return makeSystemFileError(failure, target);
    }
    flushFolderOf(to);
    return {};
}

} // namespace

FileError copyFile(const QString& source, const QString& target, const FileCopyOptions& options,
                   std::stop_token stop, const FileProgress& progress)
{
    struct stat status;
    if (options.copyLinkItself && ::lstat(QFile::encodeName(source).constData(), &status) == 0
        && S_ISLNK(status.st_mode))
        return copyLink(source, target, options, stop);

    if (source == target || isSameEntry(QFile::encodeName(source), QFile::encodeName(target), true))
        return makeFileError(FileErrorKind::SameFile, target);
    FileResult<BlockReader> opened = BlockReader::open(source, stop);
    if (!opened.ok())
        return opened.error;
    const BlockReader& reader = *opened.value;

    AtomicFileWriter writer;
    AtomicFileWriter::Options writing;
    writing.replaceReadOnly = options.replaceReadOnly;
    writing.copyAttributesFrom = source;
    writing.copyTimestamp = options.keepTimestamp;
    if (FileError error = writer.open(target, writing); !error.ok())
        return error;

    const qint64 total = reader.size();
    for (qint64 done = 0; done < total;) {
        if (stop.stop_requested())
            return makeFileError(FileErrorKind::Cancelled, target);
        FileResult<QByteArray> block = reader.read(done, blockSize);
        if (!block.ok())
            return block.error;
        // The source became shorter meanwhile: what was read is not a whole file.
        if (block.value->isEmpty())
            return makeFileError(FileErrorKind::ChangedOnDisk, source);
        if (FileError error = writer.write(*block.value); !error.ok())
            return error;
        done += block.value->size();
        if (progress)
            progress(done, total);
    }
    if (stop.stop_requested())
        return makeFileError(FileErrorKind::Cancelled, target);

    AtomicFileWriter::CommitOptions committing;
    committing.mayReplace = options.overwrite;
    committing.beforeReplace = [&](const QString& replaced) {
        return makeBackup(replaced, options.backup, BackupOccasion::Copy, stop);
    };
    return writer.commit(committing);
}

} // namespace chrono_compare
