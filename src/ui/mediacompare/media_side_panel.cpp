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

#include "mediacompare/media_side_panel.h"

#include "frame/command_icon.h"
#include "mediacompare/media_cover.h"
#include "mediacompare/media_play_bar.h"
#include "settings/scaled_sizes.h"

#include <QComboBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// media_side_panel.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: The play bar
// v0.2.25: Initial release

namespace chrono_compare {

MediaSidePanel::MediaSidePanel(MediaSide side, MediaSession& session, SoundPlayer& player, QWidget* parent)
    : QWidget(parent)
    , m_side(side)
    , m_session(session)
    , m_path(new QComboBox)
    , m_open(new QToolButton)
    , m_infoBar(new QWidget)
    , m_date(new QLabel)
    , m_size(new QLabel)
    , m_format(new QLabel)
    , m_message(new QLabel)
    , m_tree(new MediaTree(side))
    , m_cover(new MediaCover)
    , m_playBar(new MediaPlayBar(side, player))
{
    m_path->setEditable(true);
    m_path->setInsertPolicy(QComboBox::NoInsert);
    m_path->setCompleter(nullptr);
    m_path->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_path->setMinimumContentsLength(8);
    m_path->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_path->lineEdit()->setPlaceholderText(side == MediaSide::Left ? tr("Left file") : tr("Right file"));
    m_open->setIcon(artIcon(QStringLiteral("command-open-file")));
    m_open->setToolTip(tr("Open File"));
    m_open->setAutoRaise(true);
    auto* pathRow = new QHBoxLayout;
    pathRow->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(pathRow, 2);
    pathRow->addWidget(m_path);
    pathRow->addWidget(m_open);

    auto* infoRow = new QHBoxLayout(m_infoBar);
    setScaledMargins(infoRow, {4, 0, 4, 0});
    setScaledSpacing(infoRow, 16);
    for (QLabel* label : {m_date, m_size, m_format}) {
        label->setTextFormat(Qt::PlainText);
        infoRow->addWidget(label);
    }
    infoRow->addStretch();

    m_message->setTextFormat(Qt::PlainText);
    m_message->setWordWrap(true);
    m_message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    setScaledMargins(m_message, {6, 4, 6, 4});
    m_message->hide();
    m_cover->hide();

    auto* layout = new QVBoxLayout(this);
    setScaledMargins(layout, {0, 2, 0, 0});
    setScaledSpacing(layout, 2);
    layout->addLayout(pathRow);
    layout->addWidget(m_infoBar);
    layout->addWidget(m_message);
    layout->addWidget(m_tree, 1);
    layout->addWidget(m_cover);
    layout->addWidget(m_playBar);
    setFocusProxy(m_tree);

    connect(m_path->lineEdit(), &QLineEdit::returnPressed, this, &MediaSidePanel::enterPath);
    connect(m_path, &QComboBox::activated, this, &MediaSidePanel::enterPath);
    connect(m_open, &QToolButton::clicked, this, &MediaSidePanel::openRequested);
    connect(&session, &MediaSession::sideChanged, this, [this](MediaSide changed) {
        if (changed == m_side) {
            showSide();
        }
    });
    showSide();
}

void MediaSidePanel::setOptions(const MediaViewOptions& options, const MediaColors& colors)
{
    m_infoBar->setVisible(options.showFileInfo);
    m_tree->setOptions(options, colors);
}

void MediaSidePanel::setRecentPaths(const QStringList& paths)
{
    const QString text = m_path->currentText();
    m_path->clear();
    m_path->addItems(paths);
    m_path->setEditText(text);
}

void MediaSidePanel::enterPath()
{
    const QString path = m_path->currentText().trimmed();
    if (path != m_session.file(m_side).path) {
        emit pathEntered(path);
    }
    m_tree->setFocus();
}

QString MediaSidePanel::messageText() const
{
    return m_message->isHidden() ? QString() : m_message->text();
}

void MediaSidePanel::showSide()
{
    const MediaFile& file = m_session.file(m_side);
    // What the person is typing is left alone.
    if (!m_path->lineEdit()->hasFocus() || m_path->property("shown").toString() != file.path) {
        m_path->setEditText(file.path);
        m_path->setProperty("shown", file.path);
        m_path->lineEdit()->setCursorPosition(int(file.path.size()));
    }
    m_path->setToolTip(file.path);
    const MediaSession::FileState state = m_session.fileState(m_side);
    const bool isLoaded = state == MediaSession::FileState::Loaded;
    const QDateTime time = QDateTime::fromMSecsSinceEpoch(file.stamp.modifiedNanoseconds / 1000000);
    m_date->setText(isLoaded ? QLocale().toString(time, QLocale::ShortFormat) : QString());
    m_size->setText(state == MediaSession::FileState::Loading ? tr("Loading...")
                        : isLoaded ? tr("%1 bytes").arg(QLocale().toString(file.stamp.size))
                                   : QString());
    m_format->setText(isLoaded ? file.formatText : QString());
    const QString message = state == MediaSession::FileState::Failed ? file.error.reason
        : isLoaded ? file.remarks.join(QLatin1Char('\n'))
                   : QString();
    m_message->setText(message);
    m_message->setVisible(!message.isEmpty());
}

} // namespace chrono_compare
