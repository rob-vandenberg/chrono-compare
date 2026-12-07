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

#include "files/file_descriptor.h"

#include "places/places.h"

#include <QDir>
#include <QFile>

#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// file_descriptor.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Reads what lies in an archive
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

FileResult<FileDescriptor> copyPipeToTemporaryFile(int pipe, const QString& path, std::stop_token stop)
{
    QByteArray name = QFile::encodeName(QDir::tempPath() + QStringLiteral("/chrono-compare-XXXXXX"));
    FileDescriptor spool(::mkostemp(name.data(), O_CLOEXEC));
    if (!spool.valid())
        return makeSystemFileError(errno, path);
    ::unlink(name.constData());

    QByteArray buffer(64 * 1024, Qt::Uninitialized);
    for (;;) {
        if (stop.stop_requested())
            return makeFileError(FileErrorKind::Cancelled, path);
        const ssize_t count = ::read(pipe, buffer.data(), size_t(buffer.size()));
        if (count == 0)
            return spool;
        if (count > 0) {
            if (const int failure = writeFully(spool.get(), buffer.constData(), count))
                return makeSystemFileError(failure, path);
        } else if (errno == EAGAIN) {
            // The writer is still busy; look at the cancel request in between.
            pollfd waiting{pipe, POLLIN, 0};
            ::poll(&waiting, 1, 100);
        } else if (errno != EINTR) {
            return makeSystemFileError(errno, path);
        }
    }
}

} // namespace

int FileDescriptor::close()
{
    if (m_descriptor < 0)
        return 0;
    return ::close(std::exchange(m_descriptor, -1)) == 0 ? 0 : errno;
}

FileResult<FileDescriptor> openForReading(const QString& path, std::stop_token stop)
{
    // O_NONBLOCK: a named pipe without a writer must not hold the thread.
    FileDescriptor descriptor(::open(QFile::encodeName(path).constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
    if (!descriptor.valid()) {
        const int failure = errno;
        const places::StopRequested stopped = [&stop] { return stop.stop_requested(); };
        const std::optional<places::PlacePath> inPlace
            = places::mayBeInPlace(failure, path) ? places::find(path, false, stopped) : std::nullopt;
        if (!inPlace)
            return makeSystemFileError(failure, path);
        const FileResult<places::LocalCopy> copy = places::fetch(*inPlace, stopped);
        if (!copy.ok())
            return copy.error;
        // The copy may go once it is open.
        descriptor = FileDescriptor(::open(QFile::encodeName(copy.value->path).constData(), O_RDONLY | O_CLOEXEC));
        if (!descriptor.valid())
            return makeSystemFileError(errno, path);
        return descriptor;
    }
    struct stat status;
    if (::fstat(descriptor.get(), &status) != 0)
        return makeSystemFileError(errno, path);
    if (S_ISREG(status.st_mode))
        return descriptor;
    if (S_ISDIR(status.st_mode))
        return makeFileError(FileErrorKind::IsAFolder, path);
    if (S_ISFIFO(status.st_mode))
        return copyPipeToTemporaryFile(descriptor.get(), path, stop);
    // Version control programs pass /dev/null for a file that is not there.
    if (S_ISCHR(status.st_mode) && status.st_rdev == makedev(1, 3))
        return descriptor;
    return makeFileError(FileErrorKind::NotAFile, path);
}

int readFullyAt(int descriptor, qint64 offset, qint64 length, QByteArray& bytes)
{
    bytes.resize(length);
    qint64 done = 0;
    while (done < length) {
        const ssize_t count = ::pread(descriptor, bytes.data() + done, size_t(length - done), offset + done);
        if (count == 0)
            break;
        if (count > 0) {
            done += count;
        } else if (errno != EINTR) {
            const int failure = errno;
            bytes.clear();
            return failure;
        }
    }
    bytes.resize(done);
    return 0;
}

int writeFully(int descriptor, const char* data, qint64 length)
{
    while (length > 0) {
        const ssize_t count = ::write(descriptor, data, size_t(length));
        if (count >= 0) {
            data += count;
            length -= count;
        } else if (errno != EINTR) {
            return errno;
        }
    }
    return 0;
}

} // namespace chrono_compare
