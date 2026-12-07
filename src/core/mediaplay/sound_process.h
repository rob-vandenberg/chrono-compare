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

#include <QByteArray>

#include <sys/types.h>

// --- Version ------------------------------------------------------------
// sound_process.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// A child process that decodes a file (sound_child.h), killed when this goes. Without Qt's event loop, because it may
// outlive the application by a moment.
class SoundProcess
{
public:
    SoundProcess() = default;
    ~SoundProcess();
    SoundProcess(const SoundProcess&) = delete;
    SoundProcess& operator=(const SoundProcess&) = delete;

    bool start(const QByteArray& path, qint64 startFrame);
    // What there is, at once; when there is nothing for a moment, 0. Negative when the child has ended.
    ssize_t read(void* bytes, size_t length);

private:
    pid_t m_pid = 0;
    int m_answer = -1;
};

} // namespace chrono_compare
