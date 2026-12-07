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

#include "mediaplay/sound_decoder.h"

#include <QByteArray>

#include <vector>

// --- Version ------------------------------------------------------------
// aac_packets.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// One coded piece of sound.
struct AacPacket
{
    qint64 offset = 0;
    qint64 time = 0; // in the unit of timescale
    quint32 size = 0;
};

struct AacPackets
{
    SoundProblem problem = SoundProblem::None;
    QByteArray config{}; // none: each packet has a header of its own (ADTS)
    quint32 timescale = 1;
    std::vector<AacPacket> packets{};
    qint64 endTime = 0;
    qint64 startTime = 0; // what stands before is not part of the sound
};

// Every place and size of the answer lies within the file.
AacPackets mp4Packets(const BlockReader& reader);

// The end of the tag in front of the sound, or 0.
qint64 endOfId3v2(const BlockReader& reader);
bool isAdts(QByteArrayView bytes);
AacPackets adtsPackets(const BlockReader& reader, qint64 start);

} // namespace chrono_compare
