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
// sound_stream.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// The sound of a file from a frame on, decoded ahead in the background by a child process. Nothing here waits; what
// the stream still does when it is destroyed ends by itself.
class SoundStream
{
public:
    SoundStream(const QString& path, qint64 startFrame);
    ~SoundStream();
    SoundStream(const SoundStream&) = delete;
    SoundStream& operator=(const SoundStream&) = delete;

    // Known from then on: the length, or the problem.
    bool isOpen() const;
    std::optional<qint64> length() const;
    qint64 startFrame() const { return m_startFrame; }
    // Where the next frame that is taken stands in the file.
    qint64 position() const;
    // Nothing is left, and nothing more comes.
    bool isAtEnd() const;
    SoundProblem problem() const;
    FileErrorKind fileError() const;

    // For the thread of the sound device: the frames that can be taken now, and taking them.
    qint64 available() const;
    qint64 take(float* frames, qint64 count);

private:
    const qint64 m_startFrame;
    struct State;
    const std::shared_ptr<State> m_state;
};

} // namespace chrono_compare
