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
// mpeg_audio.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

struct MediaFile;

// Adds what is known of the MPEG sound between these places: its length, bit rate, sample rate and channels. False:
// there is none.
bool readMpegAudio(MediaSource& source, qint64 start, qint64 end, MediaFile& file);
// The same of AAC sound without a container.
bool readAdtsAudio(MediaSource& source, qint64 start, qint64 end, MediaFile& file);

// "0:03:25.123"
QString mediaLengthText(double seconds);
QString mediaBitRateText(double bitsPerSecond, bool isAverage);
QString mediaChannelsText(int channels);
QString mediaSampleRateText(quint64 samplesPerSecond);

} // namespace chrono_compare
