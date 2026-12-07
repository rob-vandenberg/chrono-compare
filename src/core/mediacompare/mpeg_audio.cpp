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

#include "mediacompare/mpeg_audio.h"

#include "mediacompare/media_file.h"

#include <QCoreApplication>
#include <QLocale>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>

// --- Version ------------------------------------------------------------
// mpeg_audio.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 searchLength = 256 * 1024;

struct MpegFrame
{
    int version = 1; // 1, 2, or 3 for 2.5
    int layer = 3;
    int bitRate = 0; // thousands of bits per second
    int sampleRate = 0;
    int channels = 2;
    int samples = 0;
    int length = 0; // bytes
};

constexpr int bitRates[5][15] = {
    {0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448}, // version 1, layer 1
    {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384},    // version 1, layer 2
    {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320},     // version 1, layer 3
    {0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256},    // version 2, layer 1
    {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},         // version 2, layers 2 and 3
};
constexpr int sampleRates[3] = {44100, 48000, 32000};

std::optional<MpegFrame> frameAt(QByteArrayView bytes, qsizetype offset)
{
    if (offset < 0 || offset + 4 > bytes.size()) {
        return std::nullopt;
    }
    const auto header = quint32(MediaBytes(bytes.sliced(offset, 4)).bigEndian(4));
    const auto bits = [header](int shift, quint32 mask) { return int((header >> shift) & mask); };
    const int versionBits = bits(19, 3);
    const int layerBits = bits(17, 3);
    const int rateIndex = bits(12, 15);
    const int sampleIndex = bits(10, 3);
    // A free bit rate (0) gives no length of the frame.
    if (bits(21, 0x7ff) != 0x7ff || versionBits == 1 || layerBits == 0 || rateIndex == 0 || rateIndex == 15
        || sampleIndex == 3) {
        return std::nullopt;
    }
    MpegFrame frame;
    frame.version = versionBits == 3 ? 1 : versionBits == 2 ? 2 : 3;
    frame.layer = 4 - layerBits;
    const int table = frame.version == 1 ? frame.layer - 1 : frame.layer == 1 ? 3 : 4;
    frame.bitRate = bitRates[table][rateIndex];
    frame.sampleRate = sampleRates[sampleIndex] >> (frame.version - 1);
    frame.channels = bits(6, 3) == 3 ? 1 : 2;
    frame.samples = frame.layer == 1 ? 384 : frame.layer == 3 && frame.version != 1 ? 576 : 1152;
    const int padding = bits(9, 1);
    frame.length = frame.layer == 1
        ? (12 * frame.bitRate * 1000 / frame.sampleRate + padding) * 4
        : frame.samples / 8 * frame.bitRate * 1000 / frame.sampleRate + padding;
    return frame;
}

// The first frame that another one follows: single bytes may look like a frame by chance.
qsizetype firstFrame(QByteArrayView bytes, bool isWhole)
{
    for (qsizetype offset = bytes.indexOf('\xff'); offset >= 0; offset = bytes.indexOf('\xff', offset + 1)) {
        const std::optional<MpegFrame> frame = frameAt(bytes, offset);
        if (!frame) {
            continue;
        }
        const std::optional<MpegFrame> next = frameAt(bytes, offset + frame->length);
        const bool isLast = isWhole && offset + frame->length == bytes.size();
        if (isLast || (next && next->layer == frame->layer && next->sampleRate == frame->sampleRate)) {
            return offset;
        }
    }
    return -1;
}

struct VariableRate
{
    quint64 frames = 0;
    bool isConstant = false;
};

// The number of frames, which programs that vary the bit rate write into the first one.
VariableRate variableRate(QByteArrayView bytes, qsizetype offset, const MpegFrame& frame)
{
    const int sideInfo = frame.version == 1 ? (frame.channels == 1 ? 17 : 32) : (frame.channels == 1 ? 9 : 17);
    MediaBytes xing(bytes.sliced(offset));
    xing.skip(quint64(4 + sideInfo));
    const QByteArrayView name = xing.take(4);
    if (name == "Xing" || name == "Info") {
        const bool hasFrames = (xing.bigEndian(4) & 1) != 0;
        return {hasFrames ? xing.bigEndian(4) : 0, name == "Info"};
    }
    MediaBytes other(bytes.sliced(offset));
    other.skip(4 + 32);
    if (other.take(4) == "VBRI") {
        other.skip(10);
        return {other.bigEndian(4), false};
    }
    return {};
}

} // namespace

bool readMpegAudio(MediaSource& source, qint64 start, qint64 end, MediaFile& file)
{
    const QByteArray bytes = source.read(start, std::min(end - start, searchLength));
    const qsizetype offset = firstFrame(bytes, bytes.size() == end - start);
    if (offset < 0) {
        return false;
    }
    const MpegFrame frame = *frameAt(bytes, offset);
    const VariableRate variable = variableRate(bytes, offset, frame);
    const double soundBits = double(end - start - offset) * 8;
    double bitRate = frame.bitRate * 1000.0;
    double seconds = soundBits / bitRate;
    if (variable.frames > 0) {
        seconds = double(variable.frames) * frame.samples / frame.sampleRate;
        bitRate = variable.isConstant ? bitRate : soundBits / seconds;
    }
    file.addAudio(QStringLiteral("audio-length"), mediaLengthText(seconds));
    file.addAudio(QStringLiteral("audio-bit-rate"),
                  mediaBitRateText(bitRate, variable.frames > 0 && !variable.isConstant));
    file.addAudio(QStringLiteral("audio-sample-rate"), mediaSampleRateText(quint64(frame.sampleRate)));
    file.addAudio(QStringLiteral("audio-channels"), mediaChannelsText(frame.channels));
    return true;
}

bool readAdtsAudio(MediaSource& source, qint64 start, qint64 end, MediaFile& file)
{
    static constexpr int rates[] = {96000, 88200, 64000, 48000, 44100, 32000, 24000,
                                    22050, 16000, 12000, 11025, 8000,  7350};
    const QByteArray bytes = source.read(start, std::min<qint64>(end - start, 7));
    const quint64 header = MediaBytes(bytes).bigEndian(7);
    const auto bits = [header](int shift, quint64 mask) { return int((header >> shift) & mask); };
    const int rate = bits(34, 15);
    if (bytes.size() < 7 || bits(44, 0xfff) != 0xfff || bits(41, 3) != 0 || rate >= int(std::size(rates))) {
        return false;
    }
    file.addAudio(QStringLiteral("audio-sample-rate"), mediaSampleRateText(quint64(rates[rate])));
    file.addAudio(QStringLiteral("audio-channels"), mediaChannelsText(bits(30, 7)));
    return true;
}

QString mediaLengthText(double seconds)
{
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 1e9) {
        return {};
    }
    const qint64 milliseconds = std::llround(seconds * 1000);
    const QLatin1Char zero('0');
    return QStringLiteral("%1:%2:%3.%4")
        .arg(milliseconds / 3600000)
        .arg(milliseconds / 60000 % 60, 2, 10, zero)
        .arg(milliseconds / 1000 % 60, 2, 10, zero)
        .arg(milliseconds % 1000, 3, 10, zero);
}

QString mediaBitRateText(double bitsPerSecond, bool isAverage)
{
    if (!std::isfinite(bitsPerSecond) || bitsPerSecond <= 0 || bitsPerSecond > 1e12) {
        return {};
    }
    const QString number = QLocale().toString(std::llround(bitsPerSecond / 1000));
    return (isAverage ? QCoreApplication::translate("MediaTags", "%1 kbit/s on average")
                      : QCoreApplication::translate("MediaTags", "%1 kbit/s"))
        .arg(number);
}

QString mediaChannelsText(int channels)
{
    return channels == 1 ? QCoreApplication::translate("MediaTags", "Mono")
        : channels == 2  ? QCoreApplication::translate("MediaTags", "Stereo")
                         : QString::number(channels);
}

QString mediaSampleRateText(quint64 samplesPerSecond)
{
    return QCoreApplication::translate("MediaTags", "%1 Hz").arg(QLocale().toString(samplesPerSecond));
}

} // namespace chrono_compare
