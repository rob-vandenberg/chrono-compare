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

#include "operations/item_transfer.h"

#include "files/atomic_file_writer.h"
#include "files/block_reader.h"
#include "operations/disk_item.h"
#include "places/places.h"
#include "remote/remote_login.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <memory>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// item_transfer.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote places change at once
// v0.2.31: Into, out of and inside archives
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

constexpr qint64 blockSize = 1024 * 1024;

class TransferText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::operations::TransferText)

public:
    static QString copyDiffers() { return tr("The copy is not the same as the source; the source was kept."); }
    static QString keptAs(const QString& path) { return tr("Its contents are kept in %1.").arg(path); }
};

FileError removeFile(const QString& path)
{
    return ::unlink(QFile::encodeName(path).constData()) == 0 ? FileError{} : makeSystemFileError(errno, path);
}

QByteArray linkContent(const QString& path)
{
    QByteArray content(PATH_MAX, '\0');
    const ssize_t length = ::readlink(QFile::encodeName(path).constData(), content.data(), size_t(content.size()));
    content.truncate(std::max<ssize_t>(length, 0));
    return content;
}

// Whether both are there and hold the same.
FileError verifyCopy(const QString& source, const QString& copy, std::stop_token stop)
{
    const FileError differs{FileErrorKind::Other, copy, TransferText::copyDiffers()};
    if (lookAt(source).isLink())
        return lookAt(copy).isLink() && linkContent(source) == linkContent(copy) ? FileError{} : differs;
    FileResult<BlockReader> first = BlockReader::open(source, stop);
    if (!first.ok())
        return first.error;
    FileResult<BlockReader> second = BlockReader::open(copy, stop);
    if (!second.ok())
        return second.error;
    const qint64 size = first.value->size();
    if (size != second.value->size())
        return differs;
    for (qint64 done = 0; done < size;) {
        if (stop.stop_requested())
            return makeFileError(FileErrorKind::Cancelled, copy);
        FileResult<QByteArray> a = first.value->read(done, blockSize);
        if (!a.ok())
            return a.error;
        FileResult<QByteArray> b = second.value->read(done, blockSize);
        if (!b.ok())
            return b.error;
        if (a.value->isEmpty() || *a.value != *b.value)
            return differs;
        done += a.value->size();
    }
    return {};
}

// A copy next to the place it is for, compared with its source.
FileError copyBeside(const QString& source, const QString& place, QString& temporary, std::stop_token stop,
                     const FileProgress& progress)
{
    temporary = QFile::decodeName(temporaryNameBeside(QFile::encodeName(place)));
    FileCopyOptions copying;
    copying.overwrite = false;
    copying.copyLinkItself = true;
    if (FileError error = copyFile(source, temporary, copying, stop, progress); !error.ok())
        return error;
    FileError error = verifyCopy(source, temporary, stop);
    if (!error.ok())
        removeFile(temporary);
    return error;
}

// Before something is replaced by renaming over it.
FileError prepareReplacing(const QString& target, const DiskItem& old, const TransferOptions& options,
                           std::stop_token stop)
{
    if (old.isFolder())
        return makeFileError(FileErrorKind::IsAFolder, target);
    if (old.exists && !options.overwrite)
        return makeFileError(FileErrorKind::AlreadyExists, target);
    if (!old.isRegular())
        return {};
    if (!options.replaceReadOnly && isReadOnly(target))
        return makeFileError(FileErrorKind::ReadOnly, target);
    return makeBackup(target, options.backup, BackupOccasion::Copy, stop);
}

FileError putInPlace(const QString& temporary, const QString& target, bool mayReplace)
{
    const QByteArray to = QFile::encodeName(target);
    if (!renameInPlace(QFile::encodeName(temporary), to, mayReplace))
        return makeSystemFileError(errno, target);
    flushFolderOf(to);
    return {};
}

bool isOrdinary(const DiskItem& item)
{
    return item.isRegular() || item.isLink();
}

// --- Archives -------------------------------------------------------------

// The link itself, between a disk and an archive, or inside one.
FileError copyLinkWithPlace(const QString& source, const QString& target, const DiskItem& from, const DiskItem& old,
                            const TransferOptions& options)
{
    if (old.isFolder())
        return makeFileError(FileErrorKind::IsAFolder, target);
    if (old.exists && !options.overwrite)
        return makeFileError(FileErrorKind::AlreadyExists, target);
    places::PlaceItem link;
    link.type = places::ItemType::Link;
    link.modified = from.modified().toMSecsSinceEpoch();
    link.permissions = 0777;
    link.linkTarget = linkContent(source);
    if (from.isInPlace) {
        const std::optional<places::PlacePath> place = places::find(source);
        const FileResult<places::PlaceItem> item = places::look(*place);
        if (!item.ok())
            return item.error;
        link.linkTarget = item.value->linkTarget;
    }
    if (old.isInPlace) {
        const std::optional<places::PlacePath> place = places::find(target);
        return places::change(*place,
                              [&](places::PlaceEdit& edit) { return edit.putLink(place->inside, link); });
    }
    const QByteArray to = QFile::encodeName(target);
    const QByteArray temporary = temporaryNameBeside(to);
    if (::symlink(link.linkTarget.constData(), temporary.constData()) != 0)
        return makeSystemFileError(errno, target);
    if (!renameInPlace(temporary, to, old.exists)) {
        const int failure = errno;
        ::unlink(temporary.constData());
        return makeSystemFileError(failure, target);
    }
    return {};
}

FileError copyWithPlace(const QString& source, const QString& target, const DiskItem& from, const DiskItem& old,
                        const TransferOptions& options, std::stop_token stop, const FileProgress& progress)
{
    if (from.isLink())
        return copyLinkWithPlace(source, target, from, old, options);
    FileCopyOptions copying;
    copying.overwrite = options.overwrite;
    copying.replaceReadOnly = options.replaceReadOnly;
    copying.backup = options.backup;
    return copyFile(source, target, copying, stop, progress);
}

// What was copied may go: at once, or when the archive that holds the copy is safe.
FileError removeMoved(const QString& source, const DiskItem& before, const QString& target, const DiskItem& old)
{
    const auto remove = [source, before]() -> FileError {
        const DiskItem now = lookAt(source);
        if (!now.exists || now.size() != before.size() || now.modified() != before.modified())
            return makeFileError(FileErrorKind::ChangedOnDisk, source);
        if (!now.isInPlace)
            return removeFile(source);
        const std::optional<places::PlacePath> place = places::find(source);
        return places::change(*place, [&](places::PlaceEdit& edit) { return edit.remove(place->inside); });
    };
    places::PlaceWork* work = places::PlaceWork::current();
    const std::optional<places::PlacePath> there = old.isInPlace ? places::find(target) : std::nullopt;
    if (work && there && work->startedEdit(there->container)) {
        work->afterCommit(there->container, remove);
        return {};
    }
    return remove();
}

FileError moveWithPlace(const QString& source, const QString& target, const DiskItem& from, const DiskItem& old,
                        const TransferOptions& options, std::stop_token stop, const FileProgress& progress)
{
    if (source == target)
        return makeFileError(FileErrorKind::SameFile, target);
    if (!isOrdinary(from))
        return makeFileError(FileErrorKind::NotAFile, source);
    if (old.isFolder())
        return makeFileError(FileErrorKind::IsAFolder, target);
    if (old.exists && !options.overwrite)
        return makeFileError(FileErrorKind::AlreadyExists, target);
    if (from.isInPlace && old.isInPlace && places::find(source)->container == places::find(target)->container) {
        if (old.isRegular()) {
            if (FileError error = makeBackup(target, options.backup, BackupOccasion::Copy, stop); !error.ok())
                return error;
        }
        return renameItem(source, target, old.exists);
    }
    if (FileError error = copyWithPlace(source, target, from, old, options, stop, progress); !error.ok())
        return error;
    // A copy in an archive is compared when the archive is made.
    if (!old.isInPlace && from.isRegular()) {
        if (FileError error = verifyCopy(source, target, stop); !error.ok())
            return error;
    }
    return removeMoved(source, from, target, old);
}

// A file that waits beside the one it is to replace; it goes away with the last who holds it.
struct WaitingFile
{
    WaitingFile() = default;
    WaitingFile(const WaitingFile&) = delete;
    WaitingFile& operator=(const WaitingFile&) = delete;
    ~WaitingFile()
    {
        if (!path.isEmpty())
            removeFile(path);
    }

    QString path{};
};

// Two files of one remote service change places by their names alone, so that the content of neither is ever away.
FileError exchangeAtOnce(const places::PlacePath& first, const places::PlacePath& second)
{
    const auto rename = [&first](const QString& from, const QString& to) {
        return places::change(first, [&](places::PlaceEdit& edit) { return edit.rename(from, to, false); });
    };
    const QString aside = remote::temporaryNameBeside(first.inside);
    if (FileError error = rename(first.inside, aside); !error.ok())
        return error;
    // Taken back where it can be; a cancel comes too late.
    const places::JobScope noStop({});
    FileError error = rename(second.inside, first.inside);
    if (error.ok()) {
        error = rename(aside, second.inside);
        if (error.ok())
            return {};
        if (!rename(first.inside, second.inside).ok()) {
            error.path = aside;
            return error;
        }
    }
    if (!rename(aside, first.inside).ok())
        error.path = aside;
    return error;
}

// The old content of the file in the archive stands whole beside the file on the disk before the archive is made anew, so that
// after it only a rename is left, which needs no room (OR-15).
FileError exchangeWithPlace(const QString& first, const QString& second, const DiskItem& a, const DiskItem& b,
                            std::stop_token stop, const FileProgress& progress)
{
    if (first == second)
        return makeFileError(FileErrorKind::SameFile, second);
    if (!a.isRegular() || !b.isRegular())
        return makeFileError(FileErrorKind::NotAFile, a.isRegular() ? second : first);
    if (!a.isInPlace)
        return exchangeWithPlace(second, first, b, a, stop, progress);
    // The first lies in an archive now.
    const std::optional<places::PlacePath> place = places::find(first);
    places::PlaceWork* work = places::PlaceWork::current();
    if (b.isInPlace) {
        // Two archives are made anew one after the other: when the second fails, the first has changed already.
        const std::optional<places::PlacePath> other = places::find(second);
        if (other && other->container == place->container && places::changesAtOnce(*place))
            return exchangeAtOnce(*place, *other);
        if (!work || !other || other->container != place->container) {
            return {FileErrorKind::Other, second,
                    QCoreApplication::translate("chrono_compare::ItemTransfer",
                                                "files in two different archives or services cannot be exchanged")};
        }
    }
    const FileResult<places::LocalCopy> kept = places::fetch(*place, [&stop] { return stop.stop_requested(); });
    if (!kept.ok())
        return kept.error;
    TransferOptions options;
    options.overwrite = true;
    options.replaceReadOnly = true;
    const qint64 modified = a.modified().toMSecsSinceEpoch();
    const quint32 permissions = a.status.st_mode & 0777;
    const auto setUp = [modified, permissions](const QString& file, quint32 own) -> FileError {
        setPermissions(file, permissions | own, 0777 & ~permissions, false);
        return setModified(file, systemTime(QDateTime::fromMSecsSinceEpoch(modified)), false);
    };
    if (b.isInPlace) {
        // One archive: both changes are made in one go.
        if (FileError error = copyWithPlace(second, first, b, a, options, stop, progress); !error.ok())
            return error;
        FileCopyOptions copying;
        copying.replaceReadOnly = true;
        if (FileError error = copyFile(kept.value->path, second, copying, stop); !error.ok())
            return error;
        return setUp(second, 0);
    }
    const auto waiting = std::make_shared<WaitingFile>();
    QString beside;
    if (FileError error = copyBeside(kept.value->path, second, beside, stop, progress); !error.ok())
        return error;
    waiting->path = beside;
    if (FileError error = setUp(beside, 0600); !error.ok())
        return error;
    if (FileError error = copyWithPlace(second, first, b, a, options, stop, progress); !error.ok())
        return error;
    const auto putSecond = [waiting, second]() -> FileError {
        FileError error = putInPlace(waiting->path, second, true);
        // It is the only copy of that content now: should it not have its name, it stays, and is named.
        if (!error.ok())
            error.path = waiting->path;
        waiting->path.clear();
        return error;
    };
    if (work && work->startedEdit(place->container)) {
        work->afterCommit(place->container, putSecond);
        return {};
    }
    return putSecond();
}

} // namespace

FileError copyItem(const QString& source, const QString& target, const TransferOptions& options,
                   std::stop_token stop, const FileProgress& progress)
{
    const DiskItem from = lookAt(source, options.followLinks);
    if (!from.exists)
        return from.error.ok() ? makeFileError(FileErrorKind::NotFound, source) : from.error;
    // Reading a pipe or a device could wait forever.
    if (!isOrdinary(from))
        return makeFileError(FileErrorKind::NotAFile, source);

    const DiskItem old = lookAt(target);
    if (from.isInPlace || old.isInPlace)
        return copyWithPlace(source, target, from, old, options, stop, progress);
    if (old.isLink() && !options.followLinks) {
        if (from.isRegular()) {
            if (!options.overwrite)
                return makeFileError(FileErrorKind::AlreadyExists, target);
            QString temporary;
            if (FileError error = copyBeside(source, target, temporary, stop, progress); !error.ok())
                return error;
            FileError error = putInPlace(temporary, target, true);
            if (!error.ok())
                removeFile(temporary);
            return error;
        }
    }
    FileCopyOptions copying;
    copying.overwrite = options.overwrite;
    copying.replaceReadOnly = options.replaceReadOnly;
    copying.copyLinkItself = !options.followLinks;
    copying.backup = options.backup;
    return copyFile(source, target, copying, stop, progress);
}

FileError moveByCopying(const QString& source, const QString& target, const TransferOptions& options,
                        std::stop_token stop, const FileProgress& progress)
{
    const DiskItem before = lookAt(source);
    if (!isOrdinary(before))
        return makeFileError(FileErrorKind::NotAFile, source);
    const DiskItem old = lookAt(target);
    QString temporary;
    if (FileError error = copyBeside(source, target, temporary, stop, progress); !error.ok())
        return error;
    FileError error = prepareReplacing(target, old, options, stop);
    if (error.ok())
        error = putInPlace(temporary, target, old.exists);
    if (!error.ok()) {
        removeFile(temporary);
        return error;
    }
    const DiskItem after = lookAt(source);
    if (!after.isSameAs(before) || after.size() != before.size() || after.modified() != before.modified())
        return makeFileError(FileErrorKind::ChangedOnDisk, source);
    return removeFile(source);
}

FileError moveItem(const QString& source, const QString& target, const TransferOptions& options,
                   std::stop_token stop, const FileProgress& progress)
{
    const DiskItem from = lookAt(source);
    if (!from.exists)
        return from.error.ok() ? makeFileError(FileErrorKind::NotFound, source) : from.error;
    const DiskItem old = lookAt(target);
    if (from.isInPlace || old.isInPlace)
        return moveWithPlace(source, target, from, old, options, stop, progress);
    // Two names of one file too: renaming would then do nothing at all.
    if (from.isSameAs(old))
        return makeFileError(FileErrorKind::SameFile, target);
    if (FileError error = prepareReplacing(target, old, options, stop); !error.ok())
        return error;
    if (stop.stop_requested())
        return makeFileError(FileErrorKind::Cancelled, source);
    const QByteArray to = QFile::encodeName(target);
    if (!renameInPlace(QFile::encodeName(source), to, old.exists)) {
        // Another disk.
        return errno == EXDEV ? moveByCopying(source, target, options, stop, progress)
                              : makeSystemFileError(errno, target);
    }
    flushFolderOf(to);
    flushFolderOf(QFile::encodeName(source));
    return {};
}

FileError exchangeByCopying(const QString& first, const QString& second, std::stop_token stop,
                            const FileProgress& progress)
{
    for (const QString& path : {first, second}) {
        if (!isOrdinary(lookAt(path)))
            return makeFileError(FileErrorKind::NotAFile, path);
    }
    QString forSecond;
    if (FileError error = copyBeside(first, second, forSecond, stop, progress); !error.ok())
        return error;
    QString forFirst;
    if (FileError error = copyBeside(second, first, forFirst, stop, progress); !error.ok()) {
        removeFile(forSecond);
        return error;
    }
    if (FileError error = putInPlace(forSecond, second, true); !error.ok()) {
        removeFile(forSecond);
        removeFile(forFirst);
        return error;
    }
    FileError error = putInPlace(forFirst, first, true);
    if (error.ok())
        return error;
    // What was at the second path is now only in the copy: it goes back, or stays and is named.
    QString back;
    if (copyBeside(forFirst, second, back, {}, {}).ok() && putInPlace(back, second, true).ok()) {
        removeFile(forFirst);
    } else {
        error.reason += QLatin1Char(' ') + TransferText::keptAs(forFirst);
    }
    return error;
}

FileError exchangeItems(const QString& first, const QString& second, std::stop_token stop,
                        const FileProgress& progress)
{
    const DiskItem a = lookAt(first);
    const DiskItem b = lookAt(second);
    for (const auto& [item, path] : {std::pair(a, first), std::pair(b, second)}) {
        if (!item.exists)
            return item.error.ok() ? makeFileError(FileErrorKind::NotFound, path) : item.error;
    }
    if (a.isInPlace || b.isInPlace)
        return exchangeWithPlace(first, second, a, b, stop, progress);
    if (a.isSameAs(b))
        return makeFileError(FileErrorKind::SameFile, second);
    if (::renameat2(AT_FDCWD, QFile::encodeName(first).constData(), AT_FDCWD,
                    QFile::encodeName(second).constData(), RENAME_EXCHANGE) == 0) {
        flushFolderOf(QFile::encodeName(first));
        flushFolderOf(QFile::encodeName(second));
        return {};
    }
    if (errno != EXDEV && errno != EINVAL && errno != ENOSYS && errno != ENOTSUP)
        return makeSystemFileError(errno, first);
    return exchangeByCopying(first, second, stop, progress);
}

} // namespace chrono_compare::operations
