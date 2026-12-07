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

#include "mediacompare/media_file.h"

// --- Version ------------------------------------------------------------
// media_names.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

enum class MediaTagKind { Id3, Vorbis, Mp4 };

// A field by its name in the file: "TIT2", "TITLE" or "@nam" (the copyright sign of MP4 names as @). A name that is
// not known is a field of its own.
MediaField mediaField(MediaTagKind kind, const QString& name);
// One of several of a kind: "private" with "WM/Example".
MediaField mediaField(const QString& key, const QString& detail);
// A field the person named: the same key in every kind of file.
MediaField customMediaField(const QString& name);
MediaField pictureMediaField(int type, const QString& mimeType, const QString& description, const QByteArray& bytes);
// What the key stands for, also of a field no open file has.
QString mediaCaption(const QString& key);
// The keys everyone knows, in the order they are shown in.
QStringList knownMediaKeys();
// Whether the one is shown above the other.
bool isMediaFieldBefore(const MediaField& one, const MediaField& other);

// "(17)", "17" or "(17)Rock" as ID3 writes it, or a text as it is.
QString mediaGenre(const QString& text);
// The name of the number; empty when it has none.
QString mediaGenre(int number);

} // namespace chrono_compare
