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

#include "files/block_reader.h"

#include <algorithm>
#include <cerrno>
#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// block_reader.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Tells whether the file was written into since
// v0.0.2: Initial release

namespace chrono_compare {

FileResult<BlockReader> BlockReader::open(const QString& path, std::stop_token stop)
{
    FileResult<FileDescriptor> opened = openForReading(path, stop);
    if (!opened.ok())
        return opened.error;
    struct stat status;
    if (::fstat(opened.value->get(), &status) != 0)
        return makeSystemFileError(errno, path);
    BlockReader reader;
    reader.m_path = path;
    reader.m_descriptor = std::move(*opened.value);
    reader.m_stamp = fileStampOf(status);
    return reader;
}

FileResult<QByteArray> BlockReader::read(qint64 offset, qint64 length) const
{
    if (offset < 0)
        return QByteArray();
    // Never room for more than the file holds.
    length = std::clamp<qint64>(length, 0, std::max<qint64>(0, size() - offset));
    QByteArray bytes;
    if (const int failure = readFullyAt(m_descriptor.get(), offset, length, bytes))
        return makeSystemFileError(failure, m_path);
    return bytes;
}

bool BlockReader::isUnchanged() const
{
    struct stat status;
    return ::fstat(m_descriptor.get(), &status) == 0 && fileStampOf(status) == m_stamp;
}

} // namespace chrono_compare
