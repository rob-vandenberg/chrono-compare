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

// --- Version ------------------------------------------------------------
// miniaudio_sound.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// MP3 and FLAC.
class MiniaudioSound : public SoundDecoder
{
public:
    enum class Kind { Mp3, Flac };

    // The sound starts at that byte.
    MiniaudioSound(BlockReader reader, qint64 start);
    ~MiniaudioSound() override;

    bool open(Kind kind);
    std::optional<qint64> length() const override { return m_length; }
    bool seek(qint64 frame) override;
    qint64 read(float* frames, qint64 room) override;
    SoundProblem problem() const override { return m_problem; }

private:
    struct Decoder;

    const BlockReader m_reader;
    const qint64 m_start;
    qint64 m_position;
    std::optional<qint64> m_length;
    SoundProblem m_problem = SoundProblem::None;
    std::unique_ptr<Decoder> m_decoder;
};

} // namespace chrono_compare
