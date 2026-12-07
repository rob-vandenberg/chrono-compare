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

#include "mediaplay/aac_packets.h"

// --- Version ------------------------------------------------------------
// aac_sound.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// AAC, in MP4 and in ADTS.
class AacSound : public SoundDecoder
{
public:
    AacSound(BlockReader reader, AacPackets packets);
    ~AacSound() override;

    bool open();
    std::optional<qint64> length() const override;
    bool seek(qint64 frame) override;
    qint64 read(float* frames, qint64 room) override;
    SoundProblem problem() const override { return m_problem; }

private:
    struct Decoder;

    bool startDecoder();
    bool decodeNext();
    // In frames as the decoder makes them.
    qint64 ownFrames(qint64 time) const;

    const BlockReader m_reader;
    const AacPackets m_packets;
    SoundProblem m_problem = SoundProblem::None;
    size_t m_next = 0;
    quint32 m_rate = 0; // of what the decoder makes
    qint64 m_skip = 0; // frames that are not wanted
    qint64 m_failures = 0; // since the last packet that was decoded
    std::vector<float> m_decoded;
    size_t m_used = 0; // frames of m_decoded
    std::unique_ptr<Decoder> m_decoder;
};

} // namespace chrono_compare
