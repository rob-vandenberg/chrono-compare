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

#include "mediaplay/sound_decoder.h"

#include "mediaplay/aac_packets.h"
#include "mediaplay/aac_sound.h"
#include "mediaplay/miniaudio_sound.h"

// --- Version ------------------------------------------------------------
// sound_decoder.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

OpenedSound openAac(BlockReader reader, AacPackets packets)
{
    if (packets.problem != SoundProblem::None) {
        return {.problem = packets.problem};
    }
    auto decoder = std::make_unique<AacSound>(std::move(reader), std::move(packets));
    if (!decoder->open()) {
        return {.problem = decoder->problem()};
    }
    return {.decoder = std::move(decoder)};
}

} // namespace

OpenedSound openSound(const QString& path)
{
    FileResult<BlockReader> opened = BlockReader::open(path);
    if (!opened.ok()) {
        return {.problem = SoundProblem::File, .fileError = opened.error.kind};
    }
    BlockReader reader = std::move(*opened.value);
    const qint64 start = endOfId3v2(reader);
    const FileResult<QByteArray> first = reader.read(start, 12);
    if (!first.ok()) {
        return {.problem = SoundProblem::File, .fileError = first.error.kind};
    }
    if (first.value->first(qMin<qsizetype>(8, first.value->size())).endsWith("ftyp")) {
        AacPackets packets = mp4Packets(reader);
        return openAac(std::move(reader), std::move(packets));
    }
    const bool isFlac = first.value->startsWith("fLaC");
    if (!isFlac && isAdts(*first.value)) {
        AacPackets packets = adtsPackets(reader, start);
        return openAac(std::move(reader), std::move(packets));
    }
    auto decoder = std::make_unique<MiniaudioSound>(std::move(reader), start);
    if (!decoder->open(isFlac ? MiniaudioSound::Kind::Flac : MiniaudioSound::Kind::Mp3)) {
        return {.problem = decoder->problem()};
    }
    return {.decoder = std::move(decoder)};
}

} // namespace chrono_compare
