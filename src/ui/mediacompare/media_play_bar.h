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

#include "mediaplay/sound_player.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// media_play_bar.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

class QLabel;
class QSlider;
class QToolButton;

namespace chrono_compare {

// Under a pane: plays, pauses and stops its file, and shows and changes the place in it.
class MediaPlayBar : public QWidget
{
    Q_OBJECT

public:
    MediaPlayBar(MediaSide side, SoundPlayer& player, QWidget* parent = nullptr);

    QToolButton& playButton() const { return *m_play; }
    QToolButton& stopButton() const { return *m_stop; }
    QSlider& slider() const { return *m_slider; }
    QString timeText() const;

private:
    void showState();
    void showTime(qint64 position);

    const MediaSide m_side;
    SoundPlayer& m_player;
    bool m_showsPause = false;
    QToolButton* m_play;
    QToolButton* m_stop;
    QSlider* m_slider;
    QLabel* m_time;
};

} // namespace chrono_compare
