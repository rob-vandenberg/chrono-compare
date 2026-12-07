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

#include "files/file_descriptor.h"
#include "files/file_stamp.h"

// --- Version ------------------------------------------------------------
// block_reader.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Tells whether the file was written into since
// v0.0.2: Initial release

namespace chrono_compare {

// Reads any part of a file as bytes, without holding the file in memory.
// Reading is safe from several threads at once.
class BlockReader
{
public:
    static FileResult<BlockReader> open(const QString& path, std::stop_token stop = {});

    const QString& path() const { return m_path; }
    qint64 size() const { return m_stamp.size; }
    const FileStamp& stamp() const { return m_stamp; }
    // Fewer bytes than asked only at the end of the file.
    FileResult<QByteArray> read(qint64 offset, qint64 length) const;
    // False when the opened file was written into since; another file put in its place does not count.
    bool isUnchanged() const;

private:
    BlockReader() = default;

    QString m_path;
    FileDescriptor m_descriptor;
    FileStamp m_stamp;
};

} // namespace chrono_compare
