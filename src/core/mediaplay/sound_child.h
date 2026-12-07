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
// sound_child.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// Sound is decoded in a process of its own, so that a file that crashes the decoder fails alone. What it says, through
// a pipe: SoundChildHeader; for each piece: quint32 frames (1 to largestSoundPiece) and the frames themselves; and
// after the last one: quint32 0 and quint32 SoundProblem.
struct SoundChildHeader
{
    quint32 mark = 0;
    SoundProblem problem = SoundProblem::None;
    FileErrorKind fileError = FileErrorKind::None;
    quint32 unused = 0;
    qint64 length = -1; // not known
};
inline constexpr quint32 soundChildMark = 0x43435332;
inline constexpr quint32 largestSoundPiece = 2048; // frames
inline constexpr const char* soundChildSwitch = "--decode-sound-for-the-program";

// When the program was started to decode a file: does it, and the answer is the exit code. To be asked before anything
// else, also before Qt. The arguments after the switch are the path and the frame to start at.
std::optional<int> runSoundChild(int argc, char* argv[]);

} // namespace chrono_compare
