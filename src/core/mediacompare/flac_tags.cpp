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

#include "mediacompare/flac_tags.h"

#include "mediacompare/media_names.h"
#include "mediacompare/mpeg_audio.h"

#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// flac_tags.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr int streamInfoBlock = 0;
constexpr int commentBlock = 4;
constexpr int pictureBlock = 6;
// One block is at most 16 MB; what is kept of all of them is limited too.
constexpr int mostBlocks = 1024;

void addDamaged(MediaFile& file)
{
    file.addRemark(QCoreApplication::translate("MediaTags", "The tag is damaged; what stands before it is shown."));
}

// The length in seconds, 0 when it is not told.
double addStreamInfo(QByteArrayView block, MediaFile& file)
{
    MediaBytes bytes(block);
    bytes.skip(10); // the sizes of blocks and frames
    const quint64 packed = bytes.bigEndian(8);
    const QByteArray md5 = bytes.take(16).toByteArray();
    if (!bytes.ok()) {
        addDamaged(file);
        return 0;
    }
    const quint64 rate = packed >> 44;
    const quint64 samples = packed & 0xfffffffffULL;
    double seconds = 0;
    if (rate > 0 && samples > 0) {
        seconds = double(samples) / double(rate);
        file.addAudio(QStringLiteral("audio-length"), mediaLengthText(seconds));
    }
    file.addAudio(QStringLiteral("audio-sample-rate"), mediaSampleRateText(rate));
    file.addAudio(QStringLiteral("audio-channels"), mediaChannelsText(int((packed >> 41) & 7) + 1));
    file.addAudio(QStringLiteral("audio-bits"), QString::number(((packed >> 36) & 31) + 1));
    if (md5 != QByteArray(16, '\0')) {
        file.addAudio(QStringLiteral("audio-md5"), QString::fromLatin1(md5.toHex()));
    }
    return seconds;
}

void addComments(QByteArrayView block, MediaFile& file)
{
    MediaBytes bytes(block);
    bytes.skip(bytes.littleEndian(4)); // who wrote it
    const quint64 count = bytes.littleEndian(4);
    if (!bytes.ok()) {
        addDamaged(file);
        return;
    }
    // The count is only believed as far as there are bytes.
    for (quint64 i = 0; i < count; ++i) {
        const QByteArrayView comment = bytes.take(bytes.littleEndian(4));
        if (!bytes.ok()) {
            addDamaged(file);
            return;
        }
        if (file.metadata.size() >= mostMediaFields) {
            file.addRemark(QCoreApplication::translate("MediaTags", "The file has more tags than are shown."));
            return;
        }
        const qsizetype equals = comment.indexOf('=');
        if (equals >= 0) {
            MediaField field = mediaField(MediaTagKind::Vorbis, QString::fromUtf8(comment.first(equals)));
            field.value = QString::fromUtf8(comment.sliced(equals + 1));
            file.metadata.append(field);
        }
    }
}

void addPicture(QByteArrayView block, MediaFile& file)
{
    MediaBytes bytes(block);
    const int type = int(bytes.bigEndian(4) & 0xff);
    const QString mime = QString::fromLatin1(bytes.take(bytes.bigEndian(4)));
    const QString description = QString::fromUtf8(bytes.take(bytes.bigEndian(4)));
    bytes.skip(16); // its size and colors, which the picture tells itself
    const QByteArrayView picture = bytes.take(bytes.bigEndian(4));
    if (!bytes.ok()) {
        addDamaged(file);
        return;
    }
    file.metadata.append(pictureMediaField(type, mime, description, picture.toByteArray()));
}

} // namespace

qint64 readFlac(MediaSource& source, qint64 offset, MediaFile& file)
{
    if (source.read(offset, 4) != "fLaC") {
        return -1;
    }
    file.formatText = file.formatText.isEmpty() ? QStringLiteral("FLAC") : QStringLiteral("FLAC, ") + file.formatText;
    offset += 4;
    double seconds = 0;
    qint64 kept = 0;
    bool isLast = false;
    for (int blocks = 0; !isLast; ++blocks) {
        const QByteArray header = source.read(offset, 4);
        MediaBytes bytes(header);
        const quint64 first = bytes.bigEndian(1);
        const auto length = qint64(bytes.bigEndian(3));
        offset += 4;
        if (!bytes.ok() || length > source.size() - offset || blocks >= mostBlocks) {
            addDamaged(file);
            return offset - 4;
        }
        isLast = (first & 0x80) != 0;
        const int type = int(first & 0x7f);
        const bool isRead = type == streamInfoBlock || type == commentBlock || type == pictureBlock;
        if (isRead && kept + length > largestTagBlock) {
            file.addRemark(QCoreApplication::translate("MediaTags", "The file has more tags than are shown."));
        } else if (isRead) {
            const QByteArray block = source.read(offset, length);
            kept += length;
            if (type == streamInfoBlock) {
                seconds = addStreamInfo(block, file);
            } else if (type == commentBlock) {
                addComments(block, file);
            } else {
                addPicture(block, file);
            }
        }
        offset += length;
    }
    if (seconds > 0) {
        file.addAudio(QStringLiteral("audio-bit-rate"),
                      mediaBitRateText(double(source.size() - offset) * 8 / seconds, true));
    }
    return offset;
}

} // namespace chrono_compare
