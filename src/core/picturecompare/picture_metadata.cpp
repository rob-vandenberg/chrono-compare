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

#include "picturecompare/picture_metadata.h"

#include "picturecompare/exif_reader.h"

#include <QCoreApplication>
#include <QtEndian>

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_metadata.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr qsizetype longestText = 4096;

QString imageGroup()
{
    return QCoreApplication::translate("PictureMetadata", "Image");
}

QString textOf(QByteArrayView bytes, bool isUtf8)
{
    const QByteArrayView shown = bytes.first(std::min(bytes.size(), longestText));
    return (isUtf8 ? QString::fromUtf8(shown) : QString::fromLatin1(shown)).trimmed();
}

quint32 bigFour(QByteArrayView bytes, qsizetype at)
{
    return qFromBigEndian<quint32>(bytes.data() + at);
}

quint32 littleFour(QByteArrayView bytes, qsizetype at)
{
    return qFromLittleEndian<quint32>(bytes.data() + at);
}

QByteArrayView withoutExifMark(QByteArrayView bytes)
{
    constexpr QByteArrayView mark("Exif\0\0", 6);
    return bytes.startsWith(mark) ? bytes.sliced(mark.size()) : bytes;
}

void readJpeg(QByteArrayView file, QList<PictureMetadataEntry>& entries)
{
    qsizetype at = 2;
    while (at + 4 <= file.size() && quint8(file[at]) == 0xff) {
        const quint8 marker = quint8(file[at + 1]);
        if (marker == 0xff) { // a filling byte
            ++at;
            continue;
        }
        const qsizetype length = qFromBigEndian<quint16>(file.data() + at + 2);
        // The pixels start here, or the file is damaged.
        if (marker == 0xda || marker == 0xd9 || length < 2 || at + 2 + length > file.size()) {
            return;
        }
        const QByteArrayView segment = file.sliced(at + 4, length - 2);
        if (marker == 0xe1 && segment.startsWith(QByteArrayView("Exif\0\0", 6))) {
            entries += readExif(withoutExifMark(segment));
        } else if (marker == 0xfe) {
            entries.append({imageGroup(), QCoreApplication::translate("PictureMetadata", "Comment"),
                            textOf(segment, true)});
        }
        at += 2 + length;
    }
}

void readPng(QByteArrayView file, QList<PictureMetadataEntry>& entries)
{
    qsizetype at = 8;
    while (at + 12 <= file.size()) {
        const qint64 length = bigFour(file, at);
        if (length > file.size() - at - 12) {
            return;
        }
        const QByteArrayView type = file.sliced(at + 4, 4);
        const QByteArrayView data = file.sliced(at + 8, qsizetype(length));
        if (type == "eXIf") {
            entries += readExif(withoutExifMark(data));
        } else if (type == "tEXt" || type == "iTXt") {
            const qsizetype end = data.indexOf('\0');
            QByteArrayView text = end < 0 ? QByteArrayView() : data.sliced(end + 1);
            if (type == "iTXt") {
                // Two flags (only plain texts are shown), the language and the translated name stand before the text.
                const qsizetype language = text.size() > 2 && text[0] == 0 ? text.indexOf('\0', 2) : -1;
                const qsizetype name = language < 0 ? -1 : text.indexOf('\0', language + 1);
                text = name < 0 ? QByteArrayView() : text.sliced(name + 1);
            }
            if (end > 0 && !text.isEmpty()) {
                entries.append({imageGroup(), textOf(data.first(end), false), textOf(text, type == "iTXt")});
            }
        }
        at += qsizetype(length) + 12;
    }
}

void readWebP(QByteArrayView file, QList<PictureMetadataEntry>& entries)
{
    qsizetype at = 12;
    while (at + 8 <= file.size()) {
        const qint64 length = littleFour(file, at + 4);
        if (length > file.size() - at - 8) {
            return;
        }
        if (file.sliced(at, 4) == "EXIF") {
            entries += readExif(withoutExifMark(file.sliced(at + 8, qsizetype(length))));
        }
        at += 8 + qsizetype(length + length % 2);
    }
}

// The names of a side that have not got a partner yet.
qsizetype partnerOf(const PictureMetadataEntry& entry, const QList<PictureMetadataEntry>& others,
                    const QList<bool>& used)
{
    for (qsizetype i = 0; i < others.size(); ++i) {
        if (!used.at(i) && others.at(i).name == entry.name && others.at(i).group == entry.group) {
            return i;
        }
    }
    return -1;
}

} // namespace

QList<PictureMetadataEntry> readPictureMetadata(QByteArrayView file)
{
    QList<PictureMetadataEntry> entries;
    if (file.startsWith(QByteArrayView("\xff\xd8\xff", 3))) {
        readJpeg(file, entries);
    } else if (file.startsWith(QByteArrayView("\x89PNG\r\n\x1a\n", 8))) {
        readPng(file, entries);
    } else if (file.startsWith(QByteArrayView("II*\0", 4)) || file.startsWith(QByteArrayView("MM\0*", 4))) {
        entries = readExif(file);
    } else if (file.size() > 12 && file.startsWith("RIFF") && file.sliced(8, 4) == "WEBP") {
        readWebP(file, entries);
    }
    return entries;
}

QList<PictureMetadataRow> alignPictureMetadata(const QList<PictureMetadataEntry>& left,
                                               const QList<PictureMetadataEntry>& right)
{
    QList<PictureMetadataRow> rows;
    QList<bool> used(right.size(), false);
    // A row of the right side only stands behind those of its group.
    const auto insert = [&rows](const PictureMetadataRow& row) {
        const auto last = std::find_if(rows.crbegin(), rows.crend(),
                                       [&row](const PictureMetadataRow& other) { return other.group == row.group; });
        rows.insert(last == rows.crend() ? rows.size() : rows.crend() - last, row);
    };
    for (const PictureMetadataEntry& entry : left) {
        const qsizetype partner = partnerOf(entry, right, used);
        PictureMetadataRow row{entry.group, entry.name, entry.value, {}, true};
        if (partner >= 0) {
            used[partner] = true;
            row.right = right.at(partner).value;
            row.isDifferent = row.left != row.right;
        }
        insert(row);
    }
    for (qsizetype i = 0; i < right.size(); ++i) {
        if (!used.at(i)) {
            insert({right.at(i).group, right.at(i).name, {}, right.at(i).value, true});
        }
    }
    return rows;
}

} // namespace chrono_compare
