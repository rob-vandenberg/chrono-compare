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

#include "mediaplay/sound_stream.h"

#include <QList>

// --- Version ------------------------------------------------------------
// sound_output.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// Which sound device is played on. The tests make no sound.
enum class SoundDevice { System, Silent, None };
void setSoundDevice(SoundDevice device);

// The mean of the streams, sample by sample; silence where there is nothing yet. One that is late holds up the others,
// so that they stay at the same place.
void mixSound(const QList<std::shared_ptr<SoundStream>>& streams, float* frames, qint64 count);

// An open sound device that plays streams. Opening and closing it happens in the background; nothing here waits, and
// after the destructor nothing more is heard.
class SoundOutput
{
public:
    enum class Problem { None, NoDevice, Lost, NoAnswer };

    SoundOutput();
    ~SoundOutput();
    SoundOutput(const SoundOutput&) = delete;
    SoundOutput& operator=(const SoundOutput&) = delete;

    void setStreams(const QList<std::shared_ptr<SoundStream>>& streams);
    Problem problem() const;

private:
    struct State;

    const std::shared_ptr<State> m_state;
};

} // namespace chrono_compare
