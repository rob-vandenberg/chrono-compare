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

#include "mediaplay/sound_stream.h"

#include "mediaplay/sound_child.h"
#include "mediaplay/sound_process.h"

#include <QDir>
#include <QFile>

#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <system_error>
#include <thread>

// --- Version ------------------------------------------------------------
// sound_stream.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

using Clock = std::chrono::steady_clock;

constexpr quint32 framesAhead = soundRate;
constexpr std::chrono::milliseconds moment{20};
constexpr std::chrono::seconds longestSilence{30}; // of the child: a slow disk is waited for
constexpr qint64 mayEndEarly = soundRate / 2; // a length is not always exact

} // namespace

struct SoundStream::State
{
    ma_pcm_rb ring{};
    bool hasRing = false;
    std::atomic_bool isStopped = false;
    std::atomic_bool isOpen = false;
    std::atomic_bool isDecoded = false; // to the end, or to the problem
    std::atomic<qint64> length = -1;
    std::atomic<qint64> taken = 0;
    std::atomic<SoundProblem> problem = SoundProblem::None;
    std::atomic<FileErrorKind> fileError = FileErrorKind::None;
    SoundProcess process;

    State()
    {
        hasRing =
            ma_pcm_rb_init(ma_format_f32, soundChannels, framesAhead, nullptr, nullptr, &ring) == MA_SUCCESS;
    }
    ~State()
    {
        if (hasRing) {
            ma_pcm_rb_uninit(&ring);
        }
    }
    State(const State&) = delete;
    State& operator=(const State&) = delete;

    void end(SoundProblem why)
    {
        problem = why;
        isDecoded = true;
        isOpen = true;
    }

    void run(const QByteArray& path, qint64 startFrame)
    {
        if (!hasRing || !process.start(path, startFrame)) {
            end(SoundProblem::NotStarted);
            return;
        }
        SoundChildHeader header;
        if (!receive(&header, sizeof(header))) {
            return;
        }
        if (header.mark != soundChildMark) {
            end(SoundProblem::Damaged);
            return;
        }
        fileError = header.fileError;
        length = header.length;
        if (header.problem != SoundProblem::None) {
            end(header.problem);
            return;
        }
        isOpen = true;
        feed(startFrame);
    }

    void feed(qint64 position)
    {
        std::array<float, size_t(largestSoundPiece) * soundChannels> samples{};
        for (;;) {
            quint32 frames = 0;
            if (!receive(&frames, sizeof(frames))) {
                return;
            }
            if (frames == 0) {
                auto why = SoundProblem::Damaged;
                if (receive(&why, sizeof(why))) {
                    const bool isCutOff = length >= 0 && position < length - mayEndEarly;
                    end(why == SoundProblem::None && isCutOff ? SoundProblem::Damaged : why);
                }
                return;
            }
            if (frames > largestSoundPiece) {
                end(SoundProblem::Damaged);
                return;
            }
            if (!receive(samples.data(), size_t(frames) * soundChannels * sizeof(float))
                || !put(samples.data(), frames)) {
                return;
            }
            position += frames;
        }
    }

    // False when it was stopped, and when it failed: then that was told.
    bool receive(void* bytes, size_t count)
    {
        char* rest = static_cast<char*>(bytes);
        Clock::time_point last = Clock::now();
        while (count > 0) {
            if (isStopped) {
                return false;
            }
            const ssize_t got = process.read(rest, count);
            if (got < 0 || (got == 0 && Clock::now() - last > longestSilence)) {
                end(got < 0 ? SoundProblem::Damaged : SoundProblem::Stalled);
                return false;
            }
            if (got > 0) {
                rest += got;
                count -= size_t(got);
                last = Clock::now();
            }
        }
        return true;
    }

    bool put(const float* samples, quint32 frames)
    {
        while (frames > 0) {
            if (isStopped) {
                return false;
            }
            void* place = nullptr;
            ma_uint32 room = frames;
            if (ma_pcm_rb_acquire_write(&ring, &room, &place) != MA_SUCCESS || room == 0) {
                std::this_thread::sleep_for(moment);
                continue;
            }
            std::copy_n(samples, size_t(room) * soundChannels, static_cast<float*>(place));
            ma_pcm_rb_commit_write(&ring, room);
            samples += size_t(room) * soundChannels;
            frames -= room;
        }
        return true;
    }
};

SoundStream::SoundStream(const QString& path, qint64 startFrame)
    : m_startFrame(startFrame)
    , m_state(std::make_shared<State>())
{
    const QByteArray file = QFile::encodeName(QDir::current().absoluteFilePath(path));
    try {
        std::thread([state = m_state, file, startFrame] { state->run(file, startFrame); }).detach();
    } catch (const std::system_error&) {
        m_state->end(SoundProblem::NotStarted);
    }
}

SoundStream::~SoundStream()
{
    m_state->isStopped = true;
}

bool SoundStream::isOpen() const
{
    return m_state->isOpen;
}

std::optional<qint64> SoundStream::length() const
{
    const qint64 length = m_state->length;
    return length < 0 ? std::nullopt : std::optional(length);
}

qint64 SoundStream::position() const
{
    return m_startFrame + m_state->taken;
}

bool SoundStream::isAtEnd() const
{
    return m_state->isDecoded && available() == 0;
}

SoundProblem SoundStream::problem() const
{
    return m_state->problem;
}

FileErrorKind SoundStream::fileError() const
{
    return m_state->fileError;
}

qint64 SoundStream::available() const
{
    return m_state->hasRing ? qint64(ma_pcm_rb_available_read(&m_state->ring)) : 0;
}

qint64 SoundStream::take(float* frames, qint64 count)
{
    qint64 done = 0;
    while (done < count && m_state->hasRing) {
        void* place = nullptr;
        auto ready = ma_uint32(count - done);
        if (ma_pcm_rb_acquire_read(&m_state->ring, &ready, &place) != MA_SUCCESS || ready == 0) {
            break;
        }
        std::copy_n(static_cast<const float*>(place), size_t(ready) * soundChannels, frames + done * soundChannels);
        ma_pcm_rb_commit_read(&m_state->ring, ready);
        done += ready;
    }
    m_state->taken += done;
    return done;
}

} // namespace chrono_compare
