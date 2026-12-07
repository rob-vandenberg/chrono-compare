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

#include "mediacompare/media_side.h"
#include "mediaplay/sound_output.h"

#include <QObject>
#include <QTimer>

#include <array>

// --- Version ------------------------------------------------------------
// sound_player.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

// Plays the sound of two files, one of them or both at once.
class SoundPlayer : public QObject
{
    Q_OBJECT

public:
    enum class State { Stopped, Playing, Paused };

    explicit SoundPlayer(QObject* parent = nullptr);

    // Another one stops what that side played. No path: nothing to play.
    void setFile(MediaSide side, const QString& path);
    bool hasFile(MediaSide side) const { return !at(side).path.isEmpty(); }

    // While the other side plays: at its place, and that one pauses.
    void play(MediaSide side);
    void pause(MediaSide side);
    // Both at the same place.
    void playBoth();
    void pauseBoth();
    void stop(MediaSide side);
    void seek(MediaSide side, qint64 milliseconds);

    State state(MediaSide side) const { return at(side).state; }
    bool isPlayingBoth() const;
    qint64 position(MediaSide side) const; // milliseconds
    // As far as it is known.
    std::optional<qint64> length(MediaSide side) const;

signals:
    void changed(); // a place or a length
    void stateChanged();
    void failed(const QString& reason);
    void fileFailed(chrono_compare::MediaSide side, const QString& reason);

private:
    struct Side
    {
        QString path{};
        State state = State::Stopped;
        std::shared_ptr<SoundStream> stream{};
        qint64 startFrame = 0; // of the next stream
        std::optional<qint64> length{};
        int momentsAtEnd = 0;
        bool isAtPlaceOfOther = false; // which may lie beyond the end of this one
    };

    Side& at(MediaSide side) { return m_sides.at(side == MediaSide::Left ? 0 : 1); }
    const Side& at(MediaSide side) const { return m_sides.at(side == MediaSide::Left ? 0 : 1); }
    qint64 frame(MediaSide side) const;
    void begin(MediaSide side, qint64 frame);
    void update();
    void look();
    void lookAt(MediaSide side);

    std::array<Side, 2> m_sides;
    std::unique_ptr<SoundOutput> m_output;
    QTimer m_timer;
};

} // namespace chrono_compare
