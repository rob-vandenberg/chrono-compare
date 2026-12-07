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

#include "files/block_reader.h"

#include <QByteArrayView>

// --- Version ------------------------------------------------------------
// media_source.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

// Takes numbers and pieces out of bytes, never beyond their end: what is not there is 0 or empty, and ok() is false.
class MediaBytes
{
public:
    explicit MediaBytes(QByteArrayView bytes) : m_bytes(bytes) {}

    bool ok() const { return m_ok; }
    qsizetype remaining() const { return m_bytes.size() - m_position; }
    bool atEnd() const { return remaining() == 0; }
    quint64 bigEndian(int byteCount);
    quint64 littleEndian(int byteCount);
    // ID3: seven bits of each byte.
    quint32 synchsafe();
    QByteArrayView take(quint64 length);
    QByteArrayView rest() { return take(quint64(remaining())); }
    void skip(quint64 length) { take(length); }

private:
    QByteArrayView m_bytes;
    qsizetype m_position = 0;
    bool m_ok = true;
};

// The file while it is read; every read can be stopped.
class MediaSource
{
public:
    MediaSource(const BlockReader& reader, std::stop_token stop) : m_reader(reader), m_stop(std::move(stop)) {}

    qint64 size() const { return m_reader.size(); }
    // As much as there is of it, and never more than largestTagBlock.
    QByteArray read(qint64 offset, qint64 length);
    // The first one; reading answers with nothing after it.
    const FileError& error() const { return m_error; }

private:
    const BlockReader& m_reader;
    std::stop_token m_stop;
    FileError m_error;
};

// The bytes as "58 4C 00", the first of them only when there are many.
QString mediaHexText(QByteArrayView bytes);

} // namespace chrono_compare
