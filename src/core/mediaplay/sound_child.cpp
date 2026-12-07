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

#include "mediaplay/sound_child.h"

#include <QFile>

#include <array>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// sound_child.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

constexpr rlim_t mostMemory = rlim_t(2) * 1024 * 1024 * 1024;

void limit(int resource, rlim_t most)
{
    const rlimit limits{most, most};
    ::setrlimit(resource, &limits);
}

// No memory without end, no core file, and no life after the program's. An endless loop is seen by the program.
void limitThisProcess()
{
    ::prctl(PR_SET_PDEATHSIG, SIGKILL);
    limit(RLIMIT_CORE, 0);
    limit(RLIMIT_FSIZE, 0); // it writes no file
#if !defined(__SANITIZE_ADDRESS__)
    limit(RLIMIT_AS, mostMemory);
#endif
}

bool send(int answer, const void* bytes, size_t length)
{
    const char* rest = static_cast<const char*>(bytes);
    while (length > 0) {
        const ssize_t sent = ::write(answer, rest, length);
        if (sent < 0 && errno == EINTR) {
            continue;
        }
        if (sent <= 0) {
            return false;
        }
        rest += sent;
        length -= size_t(sent);
    }
    return true;
}

bool sendSound(int answer, SoundDecoder& decoder)
{
    std::array<float, size_t(largestSoundPiece) * soundChannels> samples{};
    for (;;) {
        const auto frames = quint32(decoder.read(samples.data(), largestSoundPiece));
        if (!send(answer, &frames, sizeof(frames))) {
            return false;
        }
        if (frames == 0) {
            const SoundProblem problem = decoder.problem();
            return send(answer, &problem, sizeof(problem));
        }
        const size_t count = size_t(frames) * soundChannels;
        for (size_t i = 0; i < count; ++i) {
            // What a damaged file gives is never louder than sound can be.
            samples[i] = std::isfinite(samples[i]) ? std::fmin(std::fmax(samples[i], -1.0F), 1.0F) : 0.0F;
        }
        if (!send(answer, samples.data(), count * sizeof(float))) {
            return false;
        }
    }
}

bool sendFile(int answer, const char* path, qint64 start)
{
    const OpenedSound opened = openSound(QFile::decodeName(path));
    SoundChildHeader header{.mark = soundChildMark, .problem = opened.problem, .fileError = opened.fileError};
    if (!opened.decoder) {
        return send(answer, &header, sizeof(header));
    }
    header.length = opened.decoder->length().value_or(-1);
    // A place that cannot be reached is the end.
    const bool isBeyond = header.length >= 0 && start >= header.length;
    if (start > 0 && (isBeyond || !opened.decoder->seek(start))) {
        const std::array<quint32, 2> end{0, quint32(SoundProblem::None)};
        return send(answer, &header, sizeof(header)) && send(answer, end.data(), sizeof(end));
    }
    return send(answer, &header, sizeof(header)) && sendSound(answer, *opened.decoder);
}

} // namespace

std::optional<int> runSoundChild(int argc, char* argv[])
{
    if (argc != 4 || std::strcmp(argv[1], soundChildSwitch) != 0) {
        return std::nullopt;
    }
    // What a library may print goes nowhere near the answer.
    const int answer = ::fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 3);
    ::dup2(STDERR_FILENO, STDOUT_FILENO);
    limitThisProcess();
    return answer >= 0 && sendFile(answer, argv[2], std::strtoll(argv[3], nullptr, 10)) ? 0 : 1;
}

} // namespace chrono_compare
