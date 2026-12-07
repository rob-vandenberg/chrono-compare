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

#include "mediacompare/media_source.h"

#include "mediacompare/media_file.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// media_source.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 chunkSize = 1024 * 1024;
constexpr qsizetype longestHexText = 1024; // bytes

} // namespace

quint64 MediaBytes::bigEndian(int byteCount)
{
    quint64 number = 0;
    for (const char byte : take(quint64(byteCount))) {
        number = (number << 8) | uchar(byte);
    }
    return number;
}

quint64 MediaBytes::littleEndian(int byteCount)
{
    const QByteArrayView bytes = take(quint64(byteCount));
    quint64 number = 0;
    for (qsizetype i = bytes.size() - 1; i >= 0; --i) {
        number = (number << 8) | uchar(bytes.at(i));
    }
    return number;
}

quint32 MediaBytes::synchsafe()
{
    quint32 number = 0;
    for (const char byte : take(4)) {
        number = (number << 7) | (uchar(byte) & 0x7fU);
    }
    return number;
}

QByteArrayView MediaBytes::take(quint64 length)
{
    if (length > quint64(remaining())) {
        m_ok = false;
        m_position = m_bytes.size();
        return {};
    }
    const QByteArrayView piece = m_bytes.sliced(m_position, qsizetype(length));
    m_position += qsizetype(length);
    return piece;
}

QByteArray MediaSource::read(qint64 offset, qint64 length)
{
    QByteArray bytes;
    if (!m_error.ok() || offset < 0 || offset >= size()) {
        return bytes;
    }
    length = std::min({length, size() - offset, largestTagBlock});
    while (bytes.size() < length) {
        if (m_stop.stop_requested()) {
            m_error = makeFileError(FileErrorKind::Cancelled, m_reader.path());
            return {};
        }
        const FileResult<QByteArray> piece =
            m_reader.read(offset + bytes.size(), std::min<qint64>(chunkSize, length - bytes.size()));
        if (!piece.ok()) {
            m_error = piece.error;
            return {};
        }
        if (piece.value->isEmpty()) {
            break;
        }
        bytes += *piece.value;
    }
    return bytes;
}

QString mediaHexText(QByteArrayView bytes)
{
    const bool isCut = bytes.size() > longestHexText;
    QString text =
        QString::fromLatin1(bytes.first(std::min(bytes.size(), longestHexText)).toByteArray().toHex(' ')).toUpper();
    if (isCut) {
        text += QStringLiteral(" ...");
    }
    return text;
}

} // namespace chrono_compare
