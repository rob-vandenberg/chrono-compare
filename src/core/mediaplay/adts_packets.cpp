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

#include "mediaplay/aac_packets.h"

#include <algorithm>
#include <array>

// --- Version ------------------------------------------------------------
// adts_packets.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

constexpr qsizetype headerLength = 7;
constexpr qint64 chunkSize = 1024 * 1024;
constexpr size_t mostPackets = 10'000'000;
constexpr qint64 samplesOfPacket = 1024;
constexpr std::array<quint32, 13> sampleRates{96000, 88200, 64000, 48000, 44100, 32000, 24000,
                                              22050, 16000, 12000, 11025, 8000,  7350};

quint32 byteAt(QByteArrayView bytes, qsizetype index)
{
    return uchar(bytes.at(index));
}

// Of the header and what follows it; 0 when this is no header.
quint32 packetSize(QByteArrayView bytes)
{
    if (bytes.size() < headerLength || byteAt(bytes, 0) != 0xff || (byteAt(bytes, 1) & 0xf6) != 0xf0
        || ((byteAt(bytes, 2) >> 2) & 0xf) >= sampleRates.size()) {
        return 0;
    }
    const quint32 size = (byteAt(bytes, 3) & 3) << 11 | byteAt(bytes, 4) << 3 | byteAt(bytes, 5) >> 5;
    return size > headerLength ? size : 0;
}

} // namespace

qint64 endOfId3v2(const BlockReader& reader)
{
    const FileResult<QByteArray> read = reader.read(0, 10);
    if (!read.ok() || read.value->size() < 10 || !read.value->startsWith("ID3")) {
        return 0;
    }
    qint64 size = 0;
    for (int i = 6; i < 10; ++i) {
        size = size << 7 | (uchar(read.value->at(i)) & 0x7f);
    }
    const bool hasFooter = (uchar(read.value->at(5)) & 0x10) != 0;
    const qint64 end = size + 10 + (hasFooter ? 10 : 0);
    return end < reader.size() ? end : 0;
}

bool isAdts(QByteArrayView bytes)
{
    return packetSize(bytes) > 0;
}

AacPackets adtsPackets(const BlockReader& reader, qint64 start)
{
    AacPackets result;
    qint64 chunkStart = start;
    QByteArray chunk;
    for (qint64 offset = start; result.packets.size() < mostPackets;) {
        if (offset + headerLength > chunkStart + chunk.size()) {
            const FileResult<QByteArray> read = reader.read(offset, chunkSize);
            if (!read.ok()) {
                result.problem = SoundProblem::File;
                return result;
            }
            chunk = *read.value;
            chunkStart = offset;
        }
        const QByteArrayView header = QByteArrayView(chunk).sliced(offset - chunkStart);
        const quint32 size = packetSize(header);
        if (size == 0 || size > reader.size() - offset) {
            break; // a tag behind the sound, or a file that is cut off
        }
        if (result.packets.empty()) {
            result.timescale = sampleRates.at((byteAt(header, 2) >> 2) & 0xf);
        }
        result.packets.push_back({.offset = offset, .time = result.endTime, .size = size});
        result.endTime += samplesOfPacket * ((byteAt(header, 6) & 3) + 1);
        offset += size;
    }
    if (result.packets.empty()) {
        result.problem = SoundProblem::Damaged;
    }
    return result;
}

} // namespace chrono_compare
