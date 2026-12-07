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

#include "mediaplay/sound_output.h"

#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <thread>

// --- Version ------------------------------------------------------------
// sound_output.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::chrono::seconds longestWait{5}; // for a device that takes no sound

std::atomic<SoundDevice>& soundDevice()
{
    static std::atomic<SoundDevice> device = SoundDevice::System;
    return device;
}

} // namespace

void setSoundDevice(SoundDevice device)
{
    soundDevice() = device;
}

void mixSound(const QList<std::shared_ptr<SoundStream>>& streams, float* frames, qint64 count)
{
    std::fill_n(frames, size_t(count) * soundChannels, 0.0F);
    const float share = 1.0F / float(std::max<qsizetype>(streams.size(), 1));
    qint64 ready = streams.isEmpty() ? 0 : count;
    for (const std::shared_ptr<SoundStream>& stream : streams) {
        if (!stream->isAtEnd()) {
            ready = std::min(ready, stream->available());
        }
    }
    std::array<float, size_t(1024) * soundChannels> piece{};
    for (qint64 done = 0; done < ready;) {
        const qint64 length = std::min<qint64>(ready - done, piece.size() / soundChannels);
        for (const std::shared_ptr<SoundStream>& stream : streams) {
            const qint64 taken = stream->take(piece.data(), length);
            for (qint64 i = 0; i < taken * soundChannels; ++i) {
                frames[done * soundChannels + i] += piece[size_t(i)] * share;
            }
        }
        done += length;
    }
}

struct SoundOutput::State
{
    std::mutex mutex;
    std::condition_variable changed;
    QList<std::shared_ptr<SoundStream>> streams;
    bool isStopped = false;
    const SoundDevice wanted = soundDevice();
    std::atomic<Problem> problem = Problem::None;
    std::atomic<Clock::rep> lastAnswer = Clock::now().time_since_epoch().count();

    static void play(ma_device* device, void* frames, const void* /*recorded*/, ma_uint32 count)
    {
        auto& state = *static_cast<State*>(device->pUserData);
        state.lastAnswer = Clock::now().time_since_epoch().count();
        const std::lock_guard lock(state.mutex);
        mixSound(state.streams, static_cast<float*>(frames), count);
    }

    static void notify(const ma_device_notification* notification)
    {
        if (notification->type == ma_device_notification_type_stopped) {
            auto& state = *static_cast<State*>(notification->pDevice->pUserData);
            const std::lock_guard lock(state.mutex);
            if (!state.isStopped) {
                state.problem = Problem::Lost;
            }
        }
    }

    void run()
    {
        const std::array<ma_backend, 2> backends = wanted == SoundDevice::System
            ? std::array<ma_backend, 2>{ma_backend_pulseaudio, ma_backend_alsa}
            : std::array<ma_backend, 2>{ma_backend_null, ma_backend_null};
        ma_context context{};
        if (wanted == SoundDevice::None
            || ma_context_init(backends.data(), ma_uint32(backends.size()), nullptr, &context) != MA_SUCCESS) {
            problem = Problem::NoDevice;
            return;
        }
        playOn(context);
        ma_context_uninit(&context);
    }

    void playOn(ma_context& context)
    {
        ma_device_config config = ma_device_config_init(ma_device_type_playback);
        config.playback.format = ma_format_f32;
        config.playback.channels = soundChannels;
        config.sampleRate = soundRate;
        config.dataCallback = &State::play;
        config.notificationCallback = &State::notify;
        config.pUserData = this;
        ma_device device{};
        if (ma_device_init(&context, &config, &device) != MA_SUCCESS) {
            problem = Problem::NoDevice;
            return;
        }
        if (ma_device_start(&device) != MA_SUCCESS) {
            problem = Problem::NoDevice;
        }
        {
            std::unique_lock lock(mutex);
            changed.wait(lock, [this] { return isStopped; });
        }
        ma_device_uninit(&device);
    }
};

SoundOutput::SoundOutput() : m_state(std::make_shared<State>())
{
    try {
        std::thread([state = m_state] { state->run(); }).detach();
    } catch (const std::system_error&) {
        m_state->problem = Problem::NoDevice;
    }
}

SoundOutput::~SoundOutput()
{
    const std::lock_guard lock(m_state->mutex);
    m_state->streams.clear();
    m_state->isStopped = true;
    m_state->changed.notify_all();
}

void SoundOutput::setStreams(const QList<std::shared_ptr<SoundStream>>& streams)
{
    const std::lock_guard lock(m_state->mutex);
    m_state->streams = streams;
}

SoundOutput::Problem SoundOutput::problem() const
{
    const Problem problem = m_state->problem;
    const Clock::duration silence(Clock::now().time_since_epoch().count() - m_state->lastAnswer);
    return problem == Problem::None && silence > longestWait ? Problem::NoAnswer : problem;
}

} // namespace chrono_compare
