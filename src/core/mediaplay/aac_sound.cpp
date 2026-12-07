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

#include "mediaplay/aac_sound.h"

#include <miniaudio.h>
#include <neaacdec.h>

#include <algorithm>

// --- Version ------------------------------------------------------------
// aac_sound.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

constexpr size_t packetsToLearn = 20; // as many may be without sound at the start
constexpr size_t packetsBefore = 3; // needed to decode one in the middle
constexpr qint64 mostFailures = 500;
constexpr qint64 longestSilence = 8192;
constexpr quint32 highestRate = 192000;
constexpr int padding = 64;

} // namespace

struct AacSound::Decoder
{
    NeAACDecHandle handle = nullptr;
    ma_data_converter converter{};
    bool hasConverter = false;

    ~Decoder()
    {
        close();
        if (hasConverter) {
            ma_data_converter_uninit(&converter, nullptr);
        }
    }

    void close()
    {
        if (handle != nullptr) {
            NeAACDecClose(handle);
            handle = nullptr;
        }
    }
};

AacSound::AacSound(BlockReader reader, AacPackets packets)
    : m_reader(std::move(reader))
    , m_packets(std::move(packets))
    , m_decoder(std::make_unique<Decoder>())
{
}

AacSound::~AacSound() = default;

bool AacSound::startDecoder()
{
    m_decoder->close();
    m_decoder->handle = NeAACDecOpen();
    if (m_decoder->handle == nullptr) {
        return false;
    }
    NeAACDecConfigurationPtr config = NeAACDecGetCurrentConfiguration(m_decoder->handle);
    config->outputFormat = FAAD_FMT_FLOAT;
    config->downMatrix = 1;
    NeAACDecSetConfiguration(m_decoder->handle, config);
    unsigned long rate = 0;
    unsigned char channels = 0;
    QByteArray bytes = m_packets.config;
    if (bytes.isEmpty()) {
        const AacPacket& first = m_packets.packets.front();
        const FileResult<QByteArray> read = m_reader.read(first.offset, first.size);
        if (!read.ok()) {
            return false;
        }
        bytes = *read.value;
    }
    const auto size = static_cast<unsigned long>(bytes.size());
    bytes.append(padding, '\0');
    auto* data = reinterpret_cast<unsigned char*>(bytes.data());
    return m_packets.config.isEmpty() ? NeAACDecInit(m_decoder->handle, data, size, &rate, &channels) >= 0
                                      : NeAACDecInit2(m_decoder->handle, data, size, &rate, &channels) >= 0;
}

bool AacSound::open()
{
    m_problem = SoundProblem::Damaged;
    if (!startDecoder()) {
        return false;
    }
    // The rate is known only once there is sound.
    while (m_rate == 0 && m_next < std::min(packetsToLearn, m_packets.packets.size())) {
        if (!decodeNext()) {
            return false;
        }
    }
    if (m_rate == 0) {
        return false;
    }
    const ma_data_converter_config config = ma_data_converter_config_init(
        ma_format_f32, ma_format_f32, soundChannels, soundChannels, m_rate, soundRate);
    if (ma_data_converter_init(&config, nullptr, &m_decoder->converter) != MA_SUCCESS) {
        return false;
    }
    m_decoder->hasConverter = true;
    m_problem = SoundProblem::None;
    return seek(0);
}

std::optional<qint64> AacSound::length() const
{
    return qint64(double(m_packets.endTime - m_packets.startTime) * soundRate / m_packets.timescale);
}

qint64 AacSound::ownFrames(qint64 time) const
{
    return qint64(double(time) * m_rate / m_packets.timescale + 0.5);
}

bool AacSound::seek(qint64 frame)
{
    const qint64 wanted = m_packets.startTime + qint64(double(frame) * m_packets.timescale / soundRate);
    const auto after = std::ranges::upper_bound(m_packets.packets, wanted, {}, &AacPacket::time);
    const auto index = size_t(std::max<std::ptrdiff_t>(after - m_packets.packets.begin() - 1, 0));
    m_next = index > packetsBefore ? index - packetsBefore : 0;
    m_skip = std::max<qint64>(ownFrames(wanted) - ownFrames(m_packets.packets.at(m_next).time), 0);
    m_decoded.clear();
    m_used = 0;
    m_failures = 0;
    ma_data_converter_reset(&m_decoder->converter);
    if (!startDecoder()) {
        m_problem = SoundProblem::Damaged;
        return false;
    }
    return true;
}

// False at the end, and when nothing more can be read.
bool AacSound::decodeNext()
{
    if (m_next >= m_packets.packets.size()) {
        return false;
    }
    const AacPacket& packet = m_packets.packets.at(m_next++);
    const bool isLast = m_next == m_packets.packets.size();
    const qint64 nextTime = isLast ? m_packets.endTime : m_packets.packets.at(m_next).time;
    const FileResult<QByteArray> read = m_reader.read(packet.offset, packet.size);
    if (!read.ok()) {
        m_problem = SoundProblem::File;
        return false;
    }
    QByteArray bytes = *read.value;
    const auto size = static_cast<unsigned long>(bytes.size());
    bytes.append(padding, '\0');
    NeAACDecFrameInfo info{};
    const auto* samples = static_cast<const float*>(
        NeAACDecDecode(m_decoder->handle, &info, reinterpret_cast<unsigned char*>(bytes.data()), size));
    m_decoded.clear();
    m_used = 0;
    const bool isSound = samples != nullptr && info.error == 0 && info.samples > 0 && info.channels > 0
        && info.samplerate > 0 && info.samplerate <= highestRate;
    if (isSound && m_rate == 0) {
        m_rate = quint32(info.samplerate);
    }
    if (isSound && info.samplerate == m_rate) {
        const size_t frames = info.samples / info.channels;
        m_decoded.reserve(frames * soundChannels);
        for (size_t i = 0; i < frames; ++i) {
            m_decoded.push_back(samples[i * info.channels]);
            m_decoded.push_back(samples[i * info.channels + (info.channels > 1 ? 1 : 0)]);
        }
        m_failures = 0;
    } else {
        // What cannot be decoded is silence of the same length, so that the rest stands at its place.
        const qint64 silence = std::clamp<qint64>(ownFrames(nextTime) - ownFrames(packet.time), 0, longestSilence);
        m_decoded.assign(size_t(silence) * soundChannels, 0.0F);
        if (++m_failures > mostFailures) {
            m_problem = SoundProblem::Damaged;
            return false;
        }
    }
    if (isLast && m_rate > 0) {
        // It is filled up with what is no sound of the file.
        const auto most = size_t(std::max<qint64>(ownFrames(nextTime) - ownFrames(packet.time), 0));
        m_decoded.resize(std::min(m_decoded.size(), most * soundChannels));
    }
    const qint64 skipped = std::min(m_skip, qint64(m_decoded.size() / soundChannels));
    m_skip -= skipped;
    m_used = size_t(skipped);
    return true;
}

qint64 AacSound::read(float* frames, qint64 room)
{
    qint64 done = 0;
    while (done == 0) {
        const size_t left = m_decoded.size() / soundChannels - m_used;
        if (left == 0) {
            if (!decodeNext()) {
                return 0;
            }
            continue;
        }
        ma_uint64 taken = left;
        ma_uint64 made = ma_uint64(room);
        if (ma_data_converter_process_pcm_frames(&m_decoder->converter, m_decoded.data() + m_used * soundChannels,
                                                 &taken, frames, &made)
                != MA_SUCCESS
            || (taken == 0 && made == 0)) {
            m_problem = SoundProblem::Damaged;
            return 0;
        }
        m_used += size_t(taken);
        done = qint64(made);
    }
    return done;
}

} // namespace chrono_compare
