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

#include "mediaplay/sound_player.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// sound_player.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

constexpr int moment = 100; // milliseconds between two looks
constexpr int momentsToEnd = 3; // what the device still has is heard to its end
constexpr qint64 framesOfMillisecond = soundRate / 1000;

QString problemText(const SoundStream& stream)
{
    switch (stream.problem()) {
    case SoundProblem::File:
        return makeFileError(stream.fileError() == FileErrorKind::None ? FileErrorKind::InputOutput
                                                                       : stream.fileError(),
                             {})
            .reason;
    case SoundProblem::UnknownKind:
        return SoundPlayer::tr("The sound of this file is of a kind that cannot be played.");
    case SoundProblem::Encrypted:
        return SoundPlayer::tr("The sound of this file is protected and cannot be played.");
    case SoundProblem::Stalled:
        return SoundPlayer::tr("The sound of this file took too long to read.");
    case SoundProblem::NotStarted:
        return SoundPlayer::tr("The part of the program that plays this file could not be started.");
    case SoundProblem::Damaged:
        break;
    case SoundProblem::None:
        return {};
    }
    return SoundPlayer::tr("The sound of this file is damaged.");
}

QString problemText(SoundOutput::Problem problem)
{
    switch (problem) {
    case SoundOutput::Problem::NoDevice:
        return SoundPlayer::tr("There is no sound device that can be used.");
    case SoundOutput::Problem::Lost:
        return SoundPlayer::tr("The sound device was taken away.");
    case SoundOutput::Problem::NoAnswer:
        return SoundPlayer::tr("The sound device does not answer.");
    case SoundOutput::Problem::None:
        break;
    }
    return {};
}

} // namespace

SoundPlayer::SoundPlayer(QObject* parent) : QObject(parent)
{
    m_timer.setInterval(moment);
    connect(&m_timer, &QTimer::timeout, this, &SoundPlayer::look);
}

void SoundPlayer::setFile(MediaSide side, const QString& path)
{
    if (at(side).path != path) {
        at(side) = {.path = path};
        update();
    }
}

void SoundPlayer::play(MediaSide side)
{
    Side& own = at(side);
    const MediaSide other = otherSide(side);
    if (own.path.isEmpty() || own.state == State::Playing) {
        return;
    }
    if (at(other).state == State::Playing) {
        const qint64 place = frame(other);
        at(other).state = State::Paused;
        begin(side, place);
        own.isAtPlaceOfOther = true;
    } else if (own.state == State::Paused && own.stream) {
        own.state = State::Playing;
    } else {
        begin(side, own.startFrame);
    }
    update();
}

void SoundPlayer::pause(MediaSide side)
{
    if (state(side) == State::Playing) {
        at(side).state = State::Paused;
        update();
    }
}

void SoundPlayer::playBoth()
{
    if (!hasFile(MediaSide::Left) || !hasFile(MediaSide::Right)) {
        return;
    }
    qint64 place = std::max(frame(MediaSide::Left), frame(MediaSide::Right));
    for (const MediaSide side : {MediaSide::Right, MediaSide::Left}) {
        if (state(side) == State::Playing) {
            place = frame(side);
        }
    }
    begin(MediaSide::Left, place);
    begin(MediaSide::Right, place);
    update();
}

void SoundPlayer::pauseBoth()
{
    pause(MediaSide::Left);
    pause(MediaSide::Right);
}

void SoundPlayer::stop(MediaSide side)
{
    Side& own = at(side);
    own.state = State::Stopped;
    own.stream.reset();
    own.startFrame = 0;
    update();
}

void SoundPlayer::seek(MediaSide side, qint64 milliseconds)
{
    const qint64 place =
        std::clamp<qint64>(milliseconds * framesOfMillisecond, 0, at(side).length.value_or(0));
    // The two that play together stay together.
    const bool isBoth = isPlayingBoth();
    for (const MediaSide each : {side, otherSide(side)}) {
        if (each != side && !isBoth) {
            continue;
        }
        if (state(each) == State::Playing) {
            begin(each, place);
        } else {
            at(each).stream.reset();
            at(each).startFrame = place;
        }
    }
    update();
}

bool SoundPlayer::isPlayingBoth() const
{
    return state(MediaSide::Left) == State::Playing && state(MediaSide::Right) == State::Playing;
}

qint64 SoundPlayer::frame(MediaSide side) const
{
    const Side& own = at(side);
    return own.stream ? own.stream->position() : own.startFrame;
}

qint64 SoundPlayer::position(MediaSide side) const
{
    return frame(side) / framesOfMillisecond;
}

std::optional<qint64> SoundPlayer::length(MediaSide side) const
{
    const std::optional<qint64> frames = at(side).length;
    return frames ? std::optional(*frames / framesOfMillisecond) : std::nullopt;
}

void SoundPlayer::begin(MediaSide side, qint64 frame)
{
    Side& own = at(side);
    own.startFrame = frame;
    own.momentsAtEnd = 0;
    own.isAtPlaceOfOther = false;
    own.stream = std::make_shared<SoundStream>(own.path, frame);
    own.state = State::Playing;
}

// What is heard follows the states; the device is held only while something is.
void SoundPlayer::update()
{
    QList<std::shared_ptr<SoundStream>> streams;
    for (const Side& side : m_sides) {
        if (side.state == State::Playing) {
            streams.append(side.stream);
        }
    }
    if (streams.isEmpty()) {
        m_output.reset();
        m_timer.stop();
    } else {
        if (!m_output) {
            m_output = std::make_unique<SoundOutput>();
        }
        m_output->setStreams(streams);
        m_timer.start();
    }
    emit changed();
    emit stateChanged();
}

void SoundPlayer::look()
{
    const SoundOutput::Problem problem = m_output ? m_output->problem() : SoundOutput::Problem::None;
    if (problem != SoundOutput::Problem::None) {
        pauseBoth();
        emit failed(problemText(problem));
        return;
    }
    lookAt(MediaSide::Left);
    lookAt(MediaSide::Right);
    emit changed();
}

void SoundPlayer::lookAt(MediaSide side)
{
    Side& own = at(side);
    if (own.state != State::Playing) {
        return;
    }
    const std::shared_ptr<SoundStream> stream = own.stream;
    if (stream->isOpen() && stream->length()) {
        own.length = stream->length();
    }
    if (!stream->isAtEnd()) {
        return;
    }
    if (stream->problem() != SoundProblem::None) {
        const QString reason = problemText(*stream);
        stop(side);
        emit fileFailed(side, reason);
    } else if (own.isAtPlaceOfOther && stream->startFrame() > 0
               && stream->startFrame() >= own.length.value_or(0)) {
        // The other file is longer than this one.
        begin(side, 0);
        update();
    } else if (++own.momentsAtEnd >= momentsToEnd) {
        stop(side);
    }
}

} // namespace chrono_compare
