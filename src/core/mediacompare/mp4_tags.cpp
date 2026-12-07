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

#include "mediacompare/mp4_tags.h"

#include "mediacompare/media_names.h"
#include "mediacompare/mpeg_audio.h"

#include <QCoreApplication>
#include <QStringDecoder>

#include <algorithm>
#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// mp4_tags.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

// A file in many small pieces has thousands of boxes.
constexpr int mostBoxes = 100000;

void addDamaged(MediaFile& file)
{
    file.addRemark(QCoreApplication::translate("MediaTags", "The tag is damaged; what stands before it is shown."));
}

// The names are four bytes; the copyright sign some start with is written as @.
QString boxName(QByteArrayView name)
{
    return QString::fromLatin1(name).replace(QChar(0xa9), QLatin1Char('@'));
}

// Goes through the boxes that stand behind each other.
void eachBox(QByteArrayView bytes, MediaFile& file, const std::function<void(const QString&, QByteArrayView)>& visit)
{
    MediaBytes rest(bytes);
    while (rest.remaining() >= 8) {
        quint64 size = rest.bigEndian(4);
        const QString name = boxName(rest.take(4));
        quint64 head = 8;
        if (size == 1) {
            size = rest.bigEndian(8);
            head = 16;
        } else if (size == 0) {
            size = head + quint64(rest.remaining());
        }
        if (!rest.ok() || size < head || size - head > quint64(rest.remaining())) {
            addDamaged(file);
            return;
        }
        visit(name, rest.take(size - head));
    }
}

// The content of the first box with this name.
QByteArrayView childBox(QByteArrayView bytes, const char* name, MediaFile& file)
{
    std::optional<QByteArrayView> found;
    eachBox(bytes, file, [&found, name](const QString& child, QByteArrayView content) {
        if (!found && child == QLatin1String(name)) {
            found = content;
        }
    });
    return found.value_or(QByteArrayView());
}

double secondsOf(QByteArrayView header)
{
    MediaBytes bytes(header);
    const bool isLong = bytes.bigEndian(4) >> 24 == 1;
    bytes.skip(isLong ? 16 : 8); // when it was made and changed
    const quint64 scale = bytes.bigEndian(4);
    const quint64 length = bytes.bigEndian(isLong ? 8 : 4);
    return bytes.ok() && scale > 0 ? double(length) / double(scale) : 0;
}

QString pictureType(quint64 type, QByteArrayView bytes)
{
    if (type == 14 || bytes.startsWith("\x89PNG")) {
        return QStringLiteral("image/png");
    }
    return type == 13 || bytes.startsWith("\xff\xd8") ? QStringLiteral("image/jpeg") : QString();
}

QString valueText(const QString& name, quint64 type, QByteArrayView bytes)
{
    if (name == QLatin1String("trkn") || name == QLatin1String("disk")) {
        MediaBytes numbers(bytes);
        numbers.skip(2);
        const quint64 number = numbers.bigEndian(2);
        const quint64 total = numbers.bigEndian(2);
        return total > 0 ? QStringLiteral("%1/%2").arg(number).arg(total) : QString::number(number);
    }
    if (name == QLatin1String("gnre")) {
        // One more than in ID3.
        return mediaGenre(int(MediaBytes(bytes).bigEndian(2)) - 1);
    }
    if (type == 1) {
        return QString::fromUtf8(bytes);
    }
    if (type == 2) {
        QStringDecoder decoder(QStringDecoder::Utf16BE);
        return decoder(bytes);
    }
    // The numbers of these names are written without their type by some programs.
    static const QStringList numbers{QStringLiteral("cpil"), QStringLiteral("pgap"), QStringLiteral("tmpo"),
                                     QStringLiteral("pcst"), QStringLiteral("stik"), QStringLiteral("rtng"),
                                     QStringLiteral("tvsn"), QStringLiteral("tves")};
    const bool isNumber = type == 21 || type == 22 || numbers.contains(name);
    if (isNumber && !bytes.isEmpty() && bytes.size() <= 8) {
        const int bits = int(bytes.size()) * 8;
        const quint64 number = MediaBytes(bytes).bigEndian(int(bytes.size()));
        const bool isNegative = type == 21 && bits < 64 && (number >> (bits - 1)) != 0;
        return QString::number(isNegative ? qint64(number) - (qint64(1) << bits) : qint64(number));
    }
    return mediaHexText(bytes);
}

void addItem(const QString& name, QByteArrayView content, MediaFile& file)
{
    MediaField field = mediaField(MediaTagKind::Mp4, name);
    QString custom;
    QStringList values;
    eachBox(content, file, [&](const QString& child, QByteArrayView bytes) {
        MediaBytes box(bytes);
        if (child == QLatin1String("name")) {
            box.skip(4);
            custom = QString::fromUtf8(box.rest());
        } else if (child == QLatin1String("data")) {
            const quint64 type = box.bigEndian(4) & 0xffffff;
            box.skip(4);
            const QByteArrayView value = box.rest();
            if (!box.ok()) {
                addDamaged(file);
            } else if (name == QLatin1String("covr")) {
                // Several of them are several covers.
                file.metadata.append(pictureMediaField(3, pictureType(type, value), {}, value.toByteArray()));
            } else {
                values.append(valueText(name, type, value));
                // The text of many bytes is shortened: then the bytes decide.
                if (values.last().endsWith(QLatin1String(" ...")) && type != 1 && type != 2) {
                    field.bytes += value;
                }
            }
        }
    });
    if (name == QLatin1String("----")) {
        const MediaField named = customMediaField(custom);
        field.key = named.key;
        field.caption = named.caption;
    }
    if (!values.isEmpty()) {
        field.value = values.join(QStringLiteral("; "));
        file.metadata.append(field);
    }
}

void readItems(QByteArrayView moov, MediaFile& file)
{
    const QByteArrayView user = childBox(moov, "udta", file);
    QByteArrayView meta = childBox(user, "meta", file);
    if (meta.size() < 8) {
        return;
    }
    // A version stands in front of its boxes, but not in every file.
    if (meta.sliced(4, 4) != "hdlr" && meta.sliced(4, 4) != "ilst") {
        meta = meta.sliced(4);
    }
    eachBox(childBox(meta, "ilst", file), file, [&file](const QString& name, QByteArrayView content) {
        if (file.metadata.size() < mostMediaFields) {
            addItem(name, content, file);
        } else {
            file.addRemark(QCoreApplication::translate("MediaTags", "The file has more tags than are shown."));
        }
    });
}

void addSampleEntry(QByteArrayView media, MediaFile& file)
{
    const QByteArrayView table = childBox(childBox(media, "minf", file), "stbl", file);
    MediaBytes bytes(childBox(table, "stsd", file));
    bytes.skip(8 + 4); // the version, how many there are, and the size of this one
    const QString codec = boxName(bytes.take(4));
    bytes.skip(8 + 8);
    const int channels = int(bytes.bigEndian(2));
    const int bits = int(bytes.bigEndian(2));
    bytes.skip(4);
    const quint64 rate = bytes.bigEndian(4) >> 16;
    if (!bytes.ok()) {
        return;
    }
    if (rate > 0) {
        file.addAudio(QStringLiteral("audio-sample-rate"), mediaSampleRateText(rate));
    }
    file.addAudio(QStringLiteral("audio-channels"), mediaChannelsText(channels));
    if (codec == QLatin1String("alac")) {
        file.addAudio(QStringLiteral("audio-bits"), QString::number(bits));
    }
}

// What is told of the first track with sound.
void readTracks(QByteArrayView moov, MediaFile& file)
{
    double seconds = secondsOf(childBox(moov, "mvhd", file));
    std::optional<QByteArrayView> sound;
    eachBox(moov, file, [&](const QString& name, QByteArrayView track) {
        if (sound || name != QLatin1String("trak")) {
            return;
        }
        const QByteArrayView media = childBox(track, "mdia", file);
        MediaBytes handler(childBox(media, "hdlr", file));
        handler.skip(8);
        if (handler.take(4) == "soun") {
            sound = media;
            const double own = secondsOf(childBox(media, "mdhd", file));
            seconds = own > 0 ? own : seconds;
        }
    });
    if (seconds > 0) {
        file.addAudio(QStringLiteral("audio-length"), mediaLengthText(seconds));
        file.addAudio(QStringLiteral("audio-bit-rate"),
                      mediaBitRateText(double(file.soundLength()) * 8 / seconds, true));
    }
    if (sound) {
        addSampleEntry(*sound, file);
    }
}

} // namespace

bool readMp4(MediaSource& source, MediaFile& file)
{
    const QByteArray start = source.read(0, 12);
    if (start.size() < 12 || start.sliced(4, 4) != "ftyp") {
        return false;
    }
    file.formatText = QStringLiteral("MP4 (%1)").arg(QString::fromLatin1(start.sliced(8, 4)).trimmed());
    QByteArray moov;
    qint64 offset = 0;
    for (int boxes = 0; offset < source.size() && boxes < mostBoxes; ++boxes) {
        const QByteArray header = source.read(offset, 16);
        MediaBytes bytes(header);
        quint64 size = bytes.bigEndian(4);
        const QByteArrayView name = bytes.take(4);
        qint64 head = 8;
        if (size == 1) {
            size = bytes.bigEndian(8);
            head = 16;
        } else if (size == 0) {
            size = quint64(source.size() - offset);
        }
        if (!source.error().ok()) {
            return true;
        }
        if (!bytes.ok() || size < quint64(head)) {
            addDamaged(file);
            break;
        }
        if (size > quint64(source.size() - offset)) {
            file.addRemark(QCoreApplication::translate("MediaTags", "The file is cut off."));
            size = quint64(source.size() - offset);
            if (size < quint64(head)) {
                break;
            }
        }
        if (name == "mdat") {
            file.sound.append({offset + head, qint64(size) - head});
        } else if (name == "moov" && moov.isEmpty()) {
            moov = source.read(offset + head, qint64(size) - head);
        }
        offset += qint64(size);
    }
    if (moov.isEmpty()) {
        file.addRemark(QCoreApplication::translate("MediaTags", "The file has no tags that can be read."));
    } else {
        readTracks(moov, file);
        readItems(moov, file);
    }
    return true;
}

} // namespace chrono_compare
