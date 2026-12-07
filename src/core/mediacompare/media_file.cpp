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

#include "mediacompare/media_file.h"

#include "mediacompare/flac_tags.h"
#include "mediacompare/id3_tags.h"
#include "mediacompare/media_names.h"
#include "mediacompare/mp4_tags.h"
#include "mediacompare/mpeg_audio.h"

#include <QCoreApplication>
#include <QLocale>

#include <algorithm>

// --- Version ------------------------------------------------------------
// media_file.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

void readContent(MediaSource& source, MediaFile& file)
{
    if (readMp4(source, file)) {
        return;
    }
    const qint64 tag = std::min(readId3v2(source, 0, file), source.size());
    const qint64 flacSound = readFlac(source, tag, file);
    const qint64 start = flacSound >= 0 ? flacSound : tag;
    const qint64 end = std::max(start, source.size() - readId3v1(source, file));
    bool isSound = flacSound >= 0 || readMpegAudio(source, start, end, file);
    if (!isSound && readAdtsAudio(source, start, end, file)) {
        isSound = true;
        file.formatText += file.formatText.isEmpty() ? QStringLiteral("AAC") : QStringLiteral(", AAC");
    }
    // What is not known as sound is compared like it: two such files are never the same only because their tags are.
    file.sound.append({start, end - start});
    if (isSound) {
        return;
    }
    if (file.formatText.isEmpty()) {
        file.addRemark(QCoreApplication::translate("MediaTags", "This is not a FLAC, MP3 or MP4 file."));
    } else if (start == end) {
        file.addRemark(QCoreApplication::translate("MediaTags", "The file has no sound."));
    } else {
        file.addRemark(QCoreApplication::translate("MediaTags", "The sound of the file cannot be read."));
    }
}

} // namespace

qint64 MediaFile::soundLength() const
{
    qint64 length = 0;
    for (const MediaRange& range : sound) {
        length += range.length;
    }
    return length;
}

void MediaFile::addAudio(const QString& key, const QString& value)
{
    if (!value.isEmpty()) {
        audio.append({.key = key, .caption = mediaCaption(key), .value = value});
    }
}

void MediaFile::addRemark(const QString& remark)
{
    if (!remarks.contains(remark)) {
        remarks.append(remark);
    }
}

MediaFile loadMediaFile(const QString& path, std::stop_token stop)
{
    MediaFile file;
    file.path = path;
    if (path.isEmpty()) {
        return file;
    }
    const FileResult<BlockReader> reader = BlockReader::open(path, stop);
    if (!reader.ok()) {
        file.error = reader.error;
        return file;
    }
    file.stamp = reader.value->stamp();
    MediaSource source(*reader.value, stop);
    readContent(source, file);
    if (!source.error().ok()) {
        file.error = source.error();
        return file;
    }
    if (file.soundLength() > 0) {
        file.addAudio(QStringLiteral("audio-data"), QCoreApplication::translate("MediaTags", "%1 bytes")
                                                        .arg(QLocale().toString(file.soundLength())));
    }
    std::ranges::stable_sort(file.metadata, isMediaFieldBefore);
    std::ranges::stable_sort(file.audio, isMediaFieldBefore);
    return file;
}

} // namespace chrono_compare
