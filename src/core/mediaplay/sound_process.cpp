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

#include "mediaplay/sound_process.h"

#include "mediaplay/sound_child.h"

#include <array>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// sound_process.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

constexpr int moment = 20; // milliseconds

} // namespace

SoundProcess::~SoundProcess()
{
    if (m_pid > 0) {
        ::kill(m_pid, SIGKILL);
        while (::waitpid(m_pid, nullptr, 0) < 0 && errno == EINTR) {
        }
    }
    if (m_answer >= 0) {
        ::close(m_answer);
    }
}

bool SoundProcess::start(const QByteArray& path, qint64 startFrame)
{
    std::array<int, 2> pipe{-1, -1};
    if (::pipe2(pipe.data(), O_CLOEXEC) != 0) {
        return false;
    }
    m_answer = pipe[0];
    QByteArray name = "chrono-compare";
    QByteArray option = soundChildSwitch;
    QByteArray file = path;
    QByteArray frame = QByteArray::number(startFrame);
    const std::array<char*, 5> arguments{name.data(), option.data(), file.data(), frame.data(), nullptr};
    posix_spawn_file_actions_t actions;
    ::posix_spawn_file_actions_init(&actions);
    ::posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    ::posix_spawn_file_actions_adddup2(&actions, pipe[1], STDOUT_FILENO);
    ::posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    // Its own file, also when an update has replaced it.
    const int failed = ::posix_spawn(&m_pid, "/proc/self/exe", &actions, nullptr, arguments.data(), environ);
    ::posix_spawn_file_actions_destroy(&actions);
    ::close(pipe[1]);
    if (failed != 0) {
        m_pid = 0;
    }
    return failed == 0;
}

ssize_t SoundProcess::read(void* bytes, size_t length)
{
    pollfd ready{.fd = m_answer, .events = POLLIN, .revents = 0};
    if (::poll(&ready, 1, moment) <= 0) {
        return 0;
    }
    const ssize_t got = ::read(m_answer, bytes, length);
    if (got < 0 && (errno == EINTR || errno == EAGAIN)) {
        return 0;
    }
    return got > 0 ? got : -1;
}

} // namespace chrono_compare
