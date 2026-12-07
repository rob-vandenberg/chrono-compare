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
#include "files/file_stamp.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <stop_token>

// --- Version ------------------------------------------------------------
// media_file.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

// One thing known of a media file: a tag, a picture, or a fact of its sound.
struct MediaField
{
    QString key{};     // "title", or "private:WM/Example" for one of several of a kind
    QString caption{}; // the name that is shown
    QString value{};
    QByteArray bytes{}; // of a picture or of binary data: compared besides the value
    bool isPicture = false;
};

// A part of the file that holds sound.
struct MediaRange
{
    qint64 offset = 0;
    qint64 length = 0;
};

struct MediaFile
{
    QString path{};
    FileStamp stamp{};
    FileError error{};
    QString formatText{}; // "ID3v2.3"
    QList<MediaField> metadata{};
    QList<MediaField> audio{};
    QList<MediaRange> sound{};
    QStringList remarks{}; // what is damaged or left out, in plain words

    qint64 soundLength() const;
    void addAudio(const QString& key, const QString& value);
    // Each remark once.
    void addRemark(const QString& remark);
};

// A tag block larger than this is read up to here, and a file with more fields shows the first ones.
inline constexpr qint64 largestTagBlock = 64 * 1024 * 1024;
inline constexpr qsizetype mostMediaFields = 2000;

// Reads the tags. What the file is, is told by what it holds. A damaged file gives the tags that can be read, and
// remarks; an error is for a file that cannot be read at all.
MediaFile loadMediaFile(const QString& path, std::stop_token stop = {});

} // namespace chrono_compare
