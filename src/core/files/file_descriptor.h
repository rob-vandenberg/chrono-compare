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

#include "files/file_error.h"

#include <QByteArray>

#include <stop_token>
#include <utility>

// --- Version ------------------------------------------------------------
// file_descriptor.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// Owns one POSIX file descriptor and closes it.
class FileDescriptor
{
public:
    FileDescriptor() = default;
    explicit FileDescriptor(int descriptor) : m_descriptor(descriptor) {}
    FileDescriptor(FileDescriptor&& other) noexcept : m_descriptor(std::exchange(other.m_descriptor, -1)) {}
    FileDescriptor& operator=(FileDescriptor&& other) noexcept
    {
        if (this != &other) {
            close();
            m_descriptor = std::exchange(other.m_descriptor, -1);
        }
        return *this;
    }
    ~FileDescriptor() { close(); }

    bool valid() const { return m_descriptor >= 0; }
    int get() const { return m_descriptor; }
    // 0, or the errno of a late write error.
    int close();

private:
    int m_descriptor = -1;
};

// Opens a file so that its bytes can be read at any place. A pipe (a shell's
// <(command), standard input) is first copied into a nameless temporary file;
// /dev/null counts as an empty file. Folders, sockets and devices are refused.
FileResult<FileDescriptor> openForReading(const QString& path, std::stop_token stop = {});

// Reads up to length bytes at the offset; fewer only at the end of the file.
// Returns the errno, 0 when all went well.
int readFullyAt(int descriptor, qint64 offset, qint64 length, QByteArray& bytes);
int writeFully(int descriptor, const char* data, qint64 length);

} // namespace chrono_compare
