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

#include "mediacompare/media_play_bar.h"

#include "frame/command_icon.h"
#include "settings/scaled_sizes.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QToolButton>

#include <algorithm>
#include <limits>

// --- Version ------------------------------------------------------------
// media_play_bar.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

namespace chrono_compare {

namespace {

constexpr int smallStep = 1000; // milliseconds
constexpr int largeStep = 10000;
constexpr int iconSize = 16;

QString timeOf(qint64 milliseconds)
{
    const qint64 seconds = milliseconds / 1000;
    const QString rest = QStringLiteral("%1").arg(seconds % 60, 2, 10, QLatin1Char('0'));
    const qint64 minutes = seconds / 60;
    return minutes < 60 ? QStringLiteral("%1:%2").arg(minutes).arg(rest)
                        : QStringLiteral("%1:%2:%3").arg(minutes / 60).arg(minutes % 60, 2, 10, QLatin1Char('0')).arg(rest);
}

} // namespace

MediaPlayBar::MediaPlayBar(MediaSide side, SoundPlayer& player, QWidget* parent)
    : QWidget(parent)
    , m_side(side)
    , m_player(player)
    , m_play(new QToolButton)
    , m_stop(new QToolButton)
    , m_slider(new QSlider(Qt::Horizontal))
    , m_time(new QLabel)
{
    m_play->setIcon(artIcon(QStringLiteral("media-play")));
    m_play->setToolTip(tr("Play"));
    m_stop->setIcon(artIcon(QStringLiteral("media-stop")));
    m_stop->setToolTip(tr("Stop"));
    for (QToolButton* button : {m_play, m_stop}) {
        button->setAutoRaise(true);
        setScaledIconSize(button, iconSize);
    }
    m_slider->setSingleStep(smallStep);
    m_slider->setPageStep(largeStep);
    m_slider->setAccessibleName(tr("Position"));
    m_time->setTextFormat(Qt::PlainText);

    auto* row = new QHBoxLayout(this);
    setScaledMargins(row, {2, 0, 4, 2});
    setScaledSpacing(row, 4);
    row->addWidget(m_play);
    row->addWidget(m_stop);
    row->addWidget(m_slider, 1);
    row->addWidget(m_time);

    connect(m_play, &QToolButton::clicked, this, [this] {
        if (m_player.state(m_side) == SoundPlayer::State::Playing) {
            m_player.pause(m_side);
        } else {
            m_player.play(m_side);
        }
    });
    connect(m_stop, &QToolButton::clicked, this, [this] { m_player.stop(m_side); });
    connect(m_slider, &QSlider::sliderMoved, this, &MediaPlayBar::showTime);
    connect(m_slider, &QSlider::sliderReleased, this, [this] { m_player.seek(m_side, m_slider->value()); });
    // The keys, the wheel, and a click beside the handle.
    connect(m_slider, &QSlider::actionTriggered, this, [this](int action) {
        if (action != QSlider::SliderMove || !m_slider->isSliderDown()) {
            m_player.seek(m_side, m_slider->sliderPosition());
        }
    });
    connect(&player, &SoundPlayer::changed, this, &MediaPlayBar::showState);
    showState();
}

QString MediaPlayBar::timeText() const
{
    return m_time->text();
}

void MediaPlayBar::showState()
{
    const SoundPlayer::State state = m_player.state(m_side);
    const bool isPlaying = state == SoundPlayer::State::Playing;
    const bool hasFile = m_player.hasFile(m_side);
    const std::optional<qint64> length = m_player.length(m_side);
    if (m_showsPause != isPlaying) {
        m_showsPause = isPlaying;
        m_play->setIcon(artIcon(isPlaying ? QStringLiteral("media-pause") : QStringLiteral("media-play")));
        m_play->setToolTip(isPlaying ? tr("Pause") : tr("Play"));
    }
    m_play->setEnabled(hasFile);
    m_stop->setEnabled(state != SoundPlayer::State::Stopped);
    m_slider->setEnabled(hasFile && length.has_value());
    if (m_slider->isSliderDown()) {
        return; // the person is looking for a place
    }
    const qint64 position = m_player.position(m_side);
    m_slider->setMaximum(int(std::min<qint64>(length.value_or(0), std::numeric_limits<int>::max())));
    m_slider->setValue(int(std::min<qint64>(position, m_slider->maximum())));
    showTime(position);
}

void MediaPlayBar::showTime(qint64 position)
{
    const std::optional<qint64> length = m_player.length(m_side);
    m_time->setText(!m_player.hasFile(m_side) ? QString()
                        : length ? tr("%1 / %2").arg(timeOf(std::min(position, *length)), timeOf(*length))
                                 : timeOf(position));
}

} // namespace chrono_compare
