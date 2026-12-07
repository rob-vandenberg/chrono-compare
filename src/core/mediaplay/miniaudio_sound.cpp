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

#include "mediaplay/miniaudio_sound.h"

#include <miniaudio.h>

#include <cstring>
#include <limits>

// --- Version ------------------------------------------------------------
// miniaudio_sound.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

constexpr ma_uint32 seekPoints = 1024;

} // namespace

struct MiniaudioSound::Decoder
{
    ma_decoder decoder{};
    bool isOpen = false;

    ~Decoder()
    {
        if (isOpen) {
            ma_decoder_uninit(&decoder);
        }
    }

    static ma_result read(ma_decoder* decoder, void* bytes, size_t length, size_t* done)
    {
        auto& own = *static_cast<MiniaudioSound*>(decoder->pUserData);
        const FileResult<QByteArray> read = own.m_reader.read(own.m_position, qint64(length));
        *done = 0;
        if (!read.ok()) {
            own.m_problem = SoundProblem::File;
            return MA_IO_ERROR;
        }
        if (read.value->isEmpty()) {
            return MA_AT_END;
        }
        std::memcpy(bytes, read.value->constData(), size_t(read.value->size()));
        own.m_position += read.value->size();
        *done = size_t(read.value->size());
        return MA_SUCCESS;
    }

    static ma_result seek(ma_decoder* decoder, ma_int64 offset, ma_seek_origin origin)
    {
        auto& own = *static_cast<MiniaudioSound*>(decoder->pUserData);
        const qint64 from = origin == ma_seek_origin_start ? own.m_start
            : origin == ma_seek_origin_end                 ? own.m_reader.size()
                                                           : own.m_position;
        qint64 place = 0;
        if (qAddOverflow(from, qint64(offset), &place) || place < own.m_start || place > own.m_reader.size()) {
            return MA_BAD_SEEK;
        }
        own.m_position = place;
        return MA_SUCCESS;
    }
};

MiniaudioSound::MiniaudioSound(BlockReader reader, qint64 start)
    : m_reader(std::move(reader))
    , m_start(start)
    , m_position(start)
    , m_decoder(std::make_unique<Decoder>())
{
}

MiniaudioSound::~MiniaudioSound() = default;

bool MiniaudioSound::open(Kind kind)
{
    ma_decoder_config config = ma_decoder_config_init(ma_format_f32, soundChannels, soundRate);
    config.encodingFormat = kind == Kind::Flac ? ma_encoding_format_flac : ma_encoding_format_mp3;
    config.seekPointCount = seekPoints;
    if (ma_decoder_init(&Decoder::read, &Decoder::seek, this, &config, &m_decoder->decoder) != MA_SUCCESS) {
        if (m_problem == SoundProblem::None) {
            m_problem = kind == Kind::Flac ? SoundProblem::Damaged : SoundProblem::UnknownKind;
        }
        return false;
    }
    m_decoder->isOpen = true;
    ma_uint64 length = 0;
    if (ma_decoder_get_length_in_pcm_frames(&m_decoder->decoder, &length) == MA_SUCCESS && length > 0
        && length < ma_uint64(std::numeric_limits<qint64>::max())) {
        m_length = qint64(length);
    }
    return m_problem == SoundProblem::None;
}

bool MiniaudioSound::seek(qint64 frame)
{
    return ma_decoder_seek_to_pcm_frame(&m_decoder->decoder, ma_uint64(frame)) == MA_SUCCESS;
}

qint64 MiniaudioSound::read(float* frames, qint64 room)
{
    ma_uint64 done = 0;
    ma_decoder_read_pcm_frames(&m_decoder->decoder, frames, ma_uint64(room), &done);
    return qint64(done);
}

} // namespace chrono_compare
