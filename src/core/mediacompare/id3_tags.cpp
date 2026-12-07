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

#include "mediacompare/id3_tags.h"

#include "mediacompare/media_names.h"

#include <QCoreApplication>
#include <QStringDecoder>

#include <algorithm>

// --- Version ------------------------------------------------------------
// id3_tags.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 headerSize = 10;
constexpr qint64 id3v1Size = 128;
// Unpacked it is at most about 16 MB.
constexpr qsizetype largestPackedFrame = 16 * 1024;

// A zero byte was put behind each 0xFF, so that no player takes the tag for sound.
QByteArray withoutUnsynchronisation(QByteArrayView bytes)
{
    QByteArray result;
    result.reserve(bytes.size());
    for (qsizetype i = 0; i < bytes.size(); ++i) {
        result.append(bytes.at(i));
        if (uchar(bytes.at(i)) == 0xff && i + 1 < bytes.size() && bytes.at(i + 1) == 0) {
            ++i;
        }
    }
    return result;
}

QString decoded(int encoding, QByteArrayView bytes)
{
    switch (encoding) {
    case 1: {
        // With a byte order mark; without one it is little endian in the files there are.
        const bool isBigEndian = bytes.startsWith("\xfe\xff");
        if (isBigEndian || bytes.startsWith("\xff\xfe")) {
            bytes = bytes.sliced(2);
        }
        QStringDecoder decoder(isBigEndian ? QStringDecoder::Utf16BE : QStringDecoder::Utf16LE);
        return decoder(bytes);
    }
    case 2: {
        QStringDecoder decoder(QStringDecoder::Utf16BE);
        return decoder(bytes);
    }
    case 3:
        return QString::fromUtf8(bytes);
    default:
        return QString::fromLatin1(bytes);
    }
}

// The string up to its end mark, or all there is.
QString takeString(int encoding, MediaBytes& bytes)
{
    const QByteArrayView rest = MediaBytes(bytes).rest();
    const bool isWide = encoding == 1 || encoding == 2;
    const qsizetype width = isWide ? 2 : 1;
    qsizetype end = 0;
    while (end + width <= rest.size() && !(rest.at(end) == 0 && (!isWide || rest.at(end + 1) == 0))) {
        end += width;
    }
    const QString text = decoded(encoding, rest.first(end));
    bytes.skip(quint64(std::min(end + width, rest.size())));
    return text;
}

QString joinedStrings(int encoding, MediaBytes& bytes)
{
    QStringList strings;
    while (!bytes.atEnd()) {
        strings.append(takeString(encoding, bytes));
    }
    strings.removeAll(QString());
    return strings.join(QStringLiteral("; "));
}

void addText(const QString& name, MediaBytes& bytes, MediaFile& file)
{
    const int encoding = int(bytes.bigEndian(1));
    if (name == QLatin1String("TXXX") || name == QLatin1String("TXX")) {
        MediaField field = customMediaField(takeString(encoding, bytes));
        field.value = joinedStrings(encoding, bytes);
        file.metadata.append(field);
        return;
    }
    MediaField field = mediaField(MediaTagKind::Id3, name);
    field.value = joinedStrings(encoding, bytes);
    if (field.key == QLatin1String("genre")) {
        field.value = mediaGenre(field.value);
    }
    file.metadata.append(field);
}

void addPicture(bool isOldForm, MediaBytes& bytes, MediaFile& file)
{
    const int encoding = int(bytes.bigEndian(1));
    const QString mime = isOldForm ? QString::fromLatin1(bytes.take(3)) : takeString(0, bytes);
    const int type = int(bytes.bigEndian(1));
    const QString description = takeString(encoding, bytes);
    file.metadata.append(pictureMediaField(type, mime, description, bytes.rest().toByteArray()));
}

// Comments and lyrics: a language, a description and the text.
void addComment(const QString& name, MediaBytes& bytes, MediaFile& file)
{
    const int encoding = int(bytes.bigEndian(1));
    bytes.skip(3);
    const QString description = takeString(encoding, bytes);
    MediaField field = mediaField(mediaField(MediaTagKind::Id3, name).key, description);
    field.value = decoded(encoding, bytes.rest());
    while (field.value.endsWith(QChar(0))) {
        field.value.chop(1);
    }
    file.metadata.append(field);
}

void addBinary(MediaField field, QByteArrayView bytes, MediaFile& file)
{
    field.value = mediaHexText(bytes);
    field.bytes = bytes.toByteArray();
    file.metadata.append(field);
}

void addFrame(const QString& name, QByteArrayView content, MediaFile& file)
{
    MediaBytes bytes(content);
    const auto is = [&name](const char* one, const char* other) {
        return name == QLatin1String(one) || name == QLatin1String(other);
    };
    if (is("APIC", "PIC")) {
        addPicture(name.size() == 3, bytes, file);
    } else if (is("COMM", "COM") || is("USLT", "ULT")) {
        addComment(name, bytes, file);
    } else if (is("WXXX", "WXX")) {
        const int encoding = int(bytes.bigEndian(1));
        MediaField field = mediaField(QStringLiteral("link"), takeString(encoding, bytes));
        field.value = takeString(0, bytes);
        file.metadata.append(field);
    } else if (name == QLatin1String("PRIV")) {
        const MediaField field = mediaField(QStringLiteral("private"), takeString(0, bytes));
        addBinary(field, bytes.rest(), file);
    } else if (is("POPM", "POP")) {
        MediaField field = mediaField(QStringLiteral("rating"), takeString(0, bytes));
        const quint64 rating = bytes.bigEndian(1);
        const quint64 count = bytes.bigEndian(int(std::min<qsizetype>(8, bytes.remaining())));
        field.value = QCoreApplication::translate("MediaTags", "%1, played %2 times").arg(rating).arg(count);
        file.metadata.append(field);
    } else if (is("IPLS", "IPL") || name.startsWith(QLatin1Char('T'))) {
        addText(name, bytes, file);
    } else if (name.startsWith(QLatin1Char('W'))) {
        MediaField field = mediaField(MediaTagKind::Id3, name);
        field.value = takeString(0, bytes);
        file.metadata.append(field);
    } else {
        addBinary(mediaField(MediaTagKind::Id3, name), content, file);
    }
}

bool isFrameName(QByteArrayView name)
{
    return std::ranges::all_of(name, [](char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); });
}

// Some programs write the sizes of 2.4 as those of 2.3: the size that leads to a next frame, to padding or to the end
// is the right one.
bool leadsOn(MediaBytes ahead, quint64 size)
{
    ahead.skip(size);
    if (!ahead.ok() || ahead.remaining() < headerSize) {
        return ahead.ok();
    }
    const QByteArrayView next = ahead.take(4);
    return next.front() == 0 || isFrameName(next);
}

struct FrameFlags
{
    bool isPacked = false;
    bool isEncrypted = false;
    bool isGrouped = false;
    bool isUnsynchronised = false;
    bool hasLength = false;
};

FrameFlags frameFlags(int version, uint flags)
{
    const auto has = [flags](uint bit) { return (flags & bit) != 0; };
    if (version == 3) {
        return {.isPacked = has(0x80), .isEncrypted = has(0x40), .isGrouped = has(0x20), .hasLength = has(0x80)};
    }
    return {.isPacked = has(0x08),
            .isEncrypted = has(0x04),
            .isGrouped = has(0x40),
            .isUnsynchronised = has(0x02),
            .hasLength = has(0x01)};
}

QByteArray unpacked(QByteArrayView packed)
{
    if (packed.size() > largestPackedFrame) {
        return {};
    }
    // It wants the expected length in front; that is only a guess to it.
    const QByteArray expected("\0\1\0\0", 4);
    return qUncompress(expected + packed.toByteArray());
}

void addFlaggedFrame(const QString& name, QByteArrayView content, int version, const FrameFlags& flags,
                     MediaFile& file)
{
    const QByteArray plain = flags.isUnsynchronised ? withoutUnsynchronisation(content) : content.toByteArray();
    MediaBytes bytes(plain);
    // The order in the file is the other way around in the two versions.
    if (version == 4 && flags.isGrouped) {
        bytes.skip(1);
    }
    if (flags.hasLength) {
        bytes.skip(4);
    }
    if (version == 3 && flags.isEncrypted) {
        bytes.skip(1);
    }
    if (version == 3 && flags.isGrouped) {
        bytes.skip(1);
    }
    const QByteArrayView rest = bytes.rest();
    if (flags.isEncrypted) {
        file.addRemark(QCoreApplication::translate("MediaTags", "Encrypted tags are shown as bytes."));
        addBinary(mediaField(MediaTagKind::Id3, name), rest, file);
    } else if (!flags.isPacked) {
        addFrame(name, rest, file);
    } else if (const QByteArray whole = unpacked(rest); !whole.isEmpty()) {
        addFrame(name, whole, file);
    } else {
        file.addRemark(QCoreApplication::translate("MediaTags", "A compressed tag could not be unpacked."));
        addBinary(mediaField(MediaTagKind::Id3, name), rest, file);
    }
}

void readFrames(QByteArrayView body, int version, bool isUnsynchronised, MediaFile& file)
{
    const int nameSize = version == 2 ? 3 : 4;
    MediaBytes bytes(body);
    while (bytes.remaining() >= (version == 2 ? 6 : headerSize)) {
        const QByteArrayView name = bytes.take(quint64(nameSize));
        if (name.front() == 0) {
            return; // the padding behind the last frame
        }
        quint64 size = 0;
        FrameFlags flags;
        if (version == 2) {
            size = bytes.bigEndian(3);
        } else {
            const quint64 plainSize = MediaBytes(bytes).bigEndian(4);
            size = version == 4 ? bytes.synchsafe() : bytes.bigEndian(4);
            flags = frameFlags(version, uint(bytes.bigEndian(2) & 0xff));
            if (version == 4 && plainSize != size && !leadsOn(bytes, size) && leadsOn(bytes, plainSize)) {
                size = plainSize;
            }
            flags.isUnsynchronised = flags.isUnsynchronised || isUnsynchronised;
        }
        if (!isFrameName(name) || size > quint64(bytes.remaining())) {
            file.addRemark(
                QCoreApplication::translate("MediaTags", "The tag is damaged; what stands before it is shown."));
            return;
        }
        if (file.metadata.size() >= mostMediaFields) {
            file.addRemark(QCoreApplication::translate("MediaTags", "The file has more tags than are shown."));
            return;
        }
        addFlaggedFrame(QString::fromLatin1(name), bytes.take(size), version, flags, file);
    }
}

} // namespace

qint64 readId3v2(MediaSource& source, qint64 offset, MediaFile& file)
{
    const QByteArray header = source.read(offset, headerSize);
    MediaBytes bytes(header);
    if (header.size() < headerSize || bytes.take(3) != "ID3") {
        return 0;
    }
    const int version = int(bytes.bigEndian(1));
    const int revision = int(bytes.bigEndian(1));
    const int flags = int(bytes.bigEndian(1));
    const qint64 size = bytes.synchsafe();
    // A copy of the header may stand at the end.
    const qint64 whole = headerSize + size + (version == 4 && (flags & 0x10) != 0 ? headerSize : 0);
    file.formatText = revision == 0 ? QStringLiteral("ID3v2.%1").arg(version)
                                    : QStringLiteral("ID3v2.%1.%2").arg(version).arg(revision);
    if (version < 2 || version > 4 || (version == 2 && (flags & 0x40) != 0)) {
        file.addRemark(QCoreApplication::translate("MediaTags", "The version of the ID3 tag is not known."));
        return whole;
    }
    QByteArray body = source.read(offset + headerSize, size);
    if (body.size() < size) {
        file.addRemark(
            QCoreApplication::translate("MediaTags", "The tag is cut off; what is there of it is shown."));
    }
    if ((flags & 0x80) != 0 && version < 4) {
        body = withoutUnsynchronisation(body);
    }
    MediaBytes content(body);
    if (version > 2 && (flags & 0x40) != 0) {
        // Version 2.4 counts the size itself in.
        const quint64 extended = version == 4 ? content.synchsafe() : content.bigEndian(4);
        content.skip(version == 4 ? std::max<quint64>(extended, 4) - 4 : extended);
    }
    readFrames(content.rest(), version, version == 4 && (flags & 0x80) != 0, file);
    return whole;
}

qint64 readId3v1(MediaSource& source, MediaFile& file)
{
    const QByteArray tag = source.read(source.size() - id3v1Size, id3v1Size);
    MediaBytes bytes(tag);
    if (tag.size() < id3v1Size || bytes.take(3) != "TAG") {
        return 0;
    }
    const auto add = [&file](const char* name, const QString& value) {
        MediaField field = mediaField(MediaTagKind::Id3, QString::fromLatin1(name));
        field.value = value;
        const bool isThere = std::ranges::any_of(file.metadata, [&field](const MediaField& known) {
            return known.key == field.key || known.key.startsWith(field.key + QLatin1Char(':'));
        });
        if (!value.isEmpty() && !isThere) {
            file.metadata.append(field);
        }
    };
    const auto text = [](QByteArrayView padded) {
        const qsizetype end = padded.indexOf('\0');
        return QString::fromLatin1(end < 0 ? padded : padded.first(end)).trimmed();
    };
    add("TIT2", text(bytes.take(30)));
    add("TPE1", text(bytes.take(30)));
    add("TALB", text(bytes.take(30)));
    add("TYER", text(bytes.take(4)));
    const QByteArrayView comment = bytes.take(30);
    // Version 1.1 took the last two bytes of the comment for the track.
    const bool hasTrack = comment.at(28) == 0 && comment.at(29) != 0;
    add("COMM", text(hasTrack ? comment.first(28) : comment));
    if (hasTrack) {
        add("TRCK", QString::number(uchar(comment.at(29))));
    }
    add("TCON", mediaGenre(int(bytes.bigEndian(1))));
    const QString name = hasTrack ? QStringLiteral("ID3v1.1") : QStringLiteral("ID3v1.0");
    file.formatText += file.formatText.isEmpty() ? name : QStringLiteral(", ") + name;
    return id3v1Size;
}

} // namespace chrono_compare
