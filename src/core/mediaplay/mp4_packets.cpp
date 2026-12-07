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

#include "mediacompare/media_file.h"
#include "mediacompare/media_source.h"

#include <algorithm>
#include <optional>

// --- Version ------------------------------------------------------------
// mp4_packets.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

constexpr int mostBoxes = 100000;
constexpr quint64 mostPackets = 10'000'000;
constexpr quint32 largestPacket = 1024 * 1024;

struct Box
{
    QByteArrayView name;
    QByteArrayView content;
};

// The next one; none at the end, and when it does not fit.
std::optional<Box> nextBox(MediaBytes& bytes)
{
    if (bytes.remaining() < 8) {
        return std::nullopt;
    }
    quint64 size = bytes.bigEndian(4);
    const QByteArrayView name = bytes.take(4);
    quint64 head = 8;
    if (size == 1) {
        size = bytes.bigEndian(8);
        head = 16;
    } else if (size == 0) {
        size = head + quint64(bytes.remaining());
    }
    if (!bytes.ok() || size < head || size - head > quint64(bytes.remaining())) {
        return std::nullopt;
    }
    return Box{name, bytes.take(size - head)};
}

QByteArrayView child(QByteArrayView content, const char* name)
{
    MediaBytes bytes(content);
    while (const std::optional<Box> box = nextBox(bytes)) {
        if (box->name == name) {
            return box->content;
        }
    }
    return {};
}

QByteArray readMoov(const BlockReader& reader, bool& hasFailed)
{
    MediaSource source(reader, {});
    qint64 offset = 0;
    for (int boxes = 0; offset < reader.size() && boxes < mostBoxes; ++boxes) {
        const QByteArray header = source.read(offset, 16);
        hasFailed = !source.error().ok();
        MediaBytes bytes(header);
        quint64 size = bytes.bigEndian(4);
        const QByteArrayView name = bytes.take(4);
        qint64 head = 8;
        if (size == 1) {
            size = bytes.bigEndian(8);
            head = 16;
        } else if (size == 0) {
            size = quint64(reader.size() - offset);
        }
        if (hasFailed || !bytes.ok() || size < quint64(head) || size > quint64(reader.size() - offset)) {
            return {};
        }
        if (name == "moov") {
            const QByteArray moov = source.read(offset + head, qint64(size) - head);
            hasFailed = !source.error().ok();
            return moov;
        }
        offset += qint64(size);
    }
    return {};
}

// The length of an MPEG-4 descriptor, seven bits a byte.
quint64 descriptorLength(MediaBytes& bytes)
{
    quint64 length = 0;
    for (int i = 0; i < 4; ++i) {
        const quint64 byte = bytes.bigEndian(1);
        length = length << 7 | (byte & 0x7f);
        if ((byte & 0x80) == 0) {
            break;
        }
    }
    return length;
}

// What the decoder has to know, of the box "esds"; none when this is not AAC.
QByteArray decoderConfig(QByteArrayView esds)
{
    MediaBytes bytes(esds);
    bytes.skip(4);
    if (bytes.bigEndian(1) != 3) {
        return {};
    }
    descriptorLength(bytes);
    bytes.skip(2);
    const quint64 flags = bytes.bigEndian(1);
    bytes.skip((flags & 0x80) != 0 ? 2 : 0);
    bytes.skip((flags & 0x40) != 0 ? bytes.bigEndian(1) : 0);
    bytes.skip((flags & 0x20) != 0 ? 2 : 0);
    if (bytes.bigEndian(1) != 4) {
        return {};
    }
    descriptorLength(bytes);
    const quint64 kind = bytes.bigEndian(1);
    const bool isAac = kind == 0x40 || (kind >= 0x66 && kind <= 0x68);
    bytes.skip(12);
    if (!isAac || bytes.bigEndian(1) != 5) {
        return {};
    }
    const QByteArrayView config = bytes.take(descriptorLength(bytes));
    return bytes.ok() ? config.toByteArray() : QByteArray();
}

SoundProblem readSampleEntry(QByteArrayView table, AacPackets& result)
{
    MediaBytes description(child(table, "stsd"));
    description.skip(8);
    const std::optional<Box> entry = nextBox(description);
    if (!entry) {
        return SoundProblem::Damaged;
    }
    if (entry->name == "enca" || entry->name == "drms") {
        return SoundProblem::Encrypted;
    }
    if (entry->name != "mp4a") {
        return SoundProblem::UnknownKind;
    }
    MediaBytes bytes(entry->content);
    bytes.skip(8);
    const quint64 version = bytes.bigEndian(2);
    bytes.skip(18 + (version == 1 ? 16 : version == 2 ? 36 : 0));
    const QByteArrayView boxes = bytes.rest();
    // Some programs put it into another box.
    const QByteArrayView own = child(boxes, "esds");
    result.config = decoderConfig(own.isEmpty() ? child(child(boxes, "wave"), "esds") : own);
    return result.config.isEmpty() ? SoundProblem::UnknownKind : SoundProblem::None;
}

// A table of numbers of 4 bytes, after its version and how many rows it has.
class NumberTable
{
public:
    NumberTable(QByteArrayView content, int columns, quint64 headLength = 4) : m_columns(columns)
    {
        MediaBytes bytes(content);
        bytes.skip(headLength);
        const quint64 count = bytes.bigEndian(4);
        m_rows = bytes.rest();
        m_count = std::min(count, quint64(m_rows.size()) / quint64(4 * columns));
    }

    quint64 count() const { return m_count; }
    quint32 at(quint64 row, int column) const
    {
        MediaBytes bytes(m_rows.sliced(qsizetype((row * quint64(m_columns) + quint64(column)) * 4), 4));
        return quint32(bytes.bigEndian(4));
    }

private:
    QByteArrayView m_rows;
    quint64 m_count = 0;
    int m_columns;
};

bool readSizes(QByteArrayView table, qint64 fileSize, AacPackets& result)
{
    const QByteArrayView content = child(table, "stsz");
    MediaBytes bytes(content);
    bytes.skip(4);
    const quint64 sameSize = bytes.bigEndian(4);
    quint64 count = bytes.bigEndian(4);
    if (!bytes.ok()) {
        return false;
    }
    const NumberTable sizes(content, 1, 8);
    count = sameSize > 0 ? std::min(count, quint64(fileSize) / sameSize) : sizes.count();
    if (count > mostPackets || sameSize > largestPacket) {
        return false;
    }
    result.packets.resize(size_t(count));
    for (quint64 i = 0; i < count; ++i) {
        const quint32 size = sameSize > 0 ? quint32(sameSize) : sizes.at(i, 0);
        if (size > largestPacket) {
            return false;
        }
        result.packets[size_t(i)].size = size;
    }
    return true;
}

// The packets stand in chunks; the file tells how many stand in each. The packets that cannot be found in it are left
// out: a file that is cut off is played as far as it goes.
bool readOffsets(QByteArrayView table, qint64 fileSize, AacPackets& result)
{
    const NumberTable runs(child(table, "stsc"), 3);
    const QByteArrayView longOffsets = child(table, "co64");
    const bool isLong = !longOffsets.isEmpty();
    const NumberTable chunks(isLong ? longOffsets : child(table, "stco"), isLong ? 2 : 1);
    size_t packet = 0;
    quint64 run = 0;
    bool isWhole = true;
    for (quint64 chunk = 0; isWhole && chunk < chunks.count() && packet < result.packets.size() && runs.count() > 0;
         ++chunk) {
        while (run + 1 < runs.count() && runs.at(run + 1, 0) <= chunk + 1) {
            ++run;
        }
        const quint64 offset =
            isLong ? quint64(chunks.at(chunk, 0)) << 32 | chunks.at(chunk, 1) : chunks.at(chunk, 0);
        isWhole = offset <= quint64(fileSize);
        qint64 place = isWhole ? qint64(offset) : fileSize;
        for (quint32 i = 0; isWhole && i < runs.at(run, 1) && packet < result.packets.size(); ++i) {
            AacPacket& own = result.packets[packet];
            isWhole = qint64(own.size) <= fileSize - place;
            if (isWhole) {
                own.offset = place;
                place += own.size;
                ++packet;
            }
        }
    }
    result.packets.resize(packet);
    return !result.packets.empty();
}

// The length is the one the file tells, also when packets of it are gone.
void readTimes(QByteArrayView table, AacPackets& result)
{
    const NumberTable runs(child(table, "stts"), 2);
    size_t packet = 0;
    qint64 time = 0;
    qint64 last = 1024;
    for (quint64 run = 0; run < runs.count(); ++run) {
        // One that lasts longer than a minute is a mistake, and so is a packet more than there can be.
        last = std::min<qint64>(runs.at(run, 1), qint64(result.timescale) * 60);
        const quint64 count = std::min<quint64>(runs.at(run, 0), mostPackets);
        for (quint64 i = 0; i < count && packet < result.packets.size(); ++i) {
            result.packets[packet++].time = time + qint64(i) * last;
        }
        time += qint64(count) * last;
    }
    for (; packet < result.packets.size(); ++packet) {
        result.packets[packet].time = time;
        time += last;
    }
    result.endTime = time;
}

// What the program that made the file put in front of the sound, and behind it.
void readEdit(QByteArrayView track, quint32 movieScale, AacPackets& result)
{
    MediaBytes bytes(child(child(track, "edts"), "elst"));
    const bool isLong = bytes.bigEndian(4) >> 24 == 1;
    const int width = isLong ? 8 : 4;
    const quint64 count = bytes.bigEndian(4);
    const quint64 length = bytes.bigEndian(width);
    const quint64 start = bytes.bigEndian(width);
    if (!bytes.ok() || count != 1 || start >= quint64(result.packets.back().time)) {
        return;
    }
    result.startTime = qint64(start);
    if (movieScale > 0 && length > 0) {
        const double end = double(start) + double(length) * result.timescale / movieScale;
        result.endTime = qint64(std::min(double(result.endTime), end + 0.5));
    }
}

// The number of units in a second, of the boxes "mdhd" and "mvhd".
quint32 timescaleOf(QByteArrayView header)
{
    MediaBytes bytes(header);
    const bool isLong = bytes.bigEndian(4) >> 24 == 1;
    bytes.skip(isLong ? 16 : 8);
    const quint64 scale = bytes.bigEndian(4);
    return bytes.ok() ? quint32(scale) : 0;
}

SoundProblem readTrack(QByteArrayView moov, QByteArrayView track, qint64 fileSize, AacPackets& result)
{
    const QByteArrayView media = child(track, "mdia");
    const QByteArrayView table = child(child(media, "minf"), "stbl");
    result.timescale = timescaleOf(child(media, "mdhd"));
    if (const SoundProblem problem = readSampleEntry(table, result); problem != SoundProblem::None) {
        return problem;
    }
    if (!child(moov, "mvex").isEmpty() && NumberTable(child(table, "stco"), 1).count() == 0) {
        return SoundProblem::UnknownKind; // its sound stands in fragments
    }
    if (result.timescale == 0 || !readSizes(table, fileSize, result) || !readOffsets(table, fileSize, result)) {
        return SoundProblem::Damaged;
    }
    readTimes(table, result);
    readEdit(track, timescaleOf(child(moov, "mvhd")), result);
    return SoundProblem::None;
}

} // namespace

AacPackets mp4Packets(const BlockReader& reader)
{
    AacPackets result;
    bool hasFailed = false;
    const QByteArray moov = readMoov(reader, hasFailed);
    if (moov.isEmpty()) {
        result.problem = hasFailed ? SoundProblem::File : SoundProblem::Damaged;
        return result;
    }
    MediaBytes bytes(moov);
    while (const std::optional<Box> box = nextBox(bytes)) {
        MediaBytes handler(child(child(box->content, "mdia"), "hdlr"));
        handler.skip(8);
        if (box->name == "trak" && handler.take(4) == "soun") {
            result.problem = readTrack(moov, box->content, reader.size(), result);
            return result;
        }
    }
    result.problem = SoundProblem::UnknownKind; // it has no sound
    return result;
}

} // namespace chrono_compare
