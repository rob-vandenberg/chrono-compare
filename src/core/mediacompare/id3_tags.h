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

#include "mediacompare/media_source.h"

// --- Version ------------------------------------------------------------
// id3_tags.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

struct MediaFile;

// Adds the ID3v2 tag at this place; the length of it, 0 when there is none.
qint64 readId3v2(MediaSource& source, qint64 offset, MediaFile& file);
// Adds what only the ID3v1 tag at the end has; the length of it, 0 when there is none.
qint64 readId3v1(MediaSource& source, MediaFile& file);

} // namespace chrono_compare
