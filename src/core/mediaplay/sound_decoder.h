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

#include "files/block_reader.h"

#include <QtGlobal>

#include <memory>
#include <optional>

// --- Version ------------------------------------------------------------
// sound_decoder.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// Every decoder gives its sound so: interleaved float samples, whatever the file holds.
inline constexpr quint32 soundRate = 48000;
inline constexpr quint32 soundChannels = 2;

enum class SoundProblem : quint32 {
    None,
    File, // it cannot be opened or read
    UnknownKind,
    Encrypted,
    Damaged,
    Stalled,
    NotStarted, // the part of the program that decodes it
};

// The sound of one file. Not for the thread that draws the window.
class SoundDecoder
{
public:
    virtual ~SoundDecoder() = default;

    // In frames of soundRate, as everywhere here; none when the file does not tell.
    virtual std::optional<qint64> length() const = 0;
    virtual bool seek(qint64 frame) = 0;
    // Fewer frames than there is room for; 0 at the end, and when the file turns out damaged.
    virtual qint64 read(float* frames, qint64 room) = 0;
    // Why the end came.
    virtual SoundProblem problem() const { return SoundProblem::None; }
};

struct OpenedSound
{
    std::unique_ptr<SoundDecoder> decoder{};
    SoundProblem problem = SoundProblem::None;
    FileErrorKind fileError = FileErrorKind::None;
};

// What a file is, is told by what it holds.
OpenedSound openSound(const QString& path);

} // namespace chrono_compare
