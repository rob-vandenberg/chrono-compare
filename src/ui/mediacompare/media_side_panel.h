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

#include "mediacompare/media_session.h"
#include "mediacompare/media_tree.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// media_side_panel.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: The play bar
// v0.2.25: Initial release

class QComboBox;
class QLabel;
class QToolButton;

namespace chrono_compare {

class MediaCover;
class MediaPlayBar;
class SoundPlayer;

// One side: the path, what is known of the file, its items and the picture of the current one.
class MediaSidePanel : public QWidget
{
    Q_OBJECT

public:
    MediaSidePanel(MediaSide side, MediaSession& session, SoundPlayer& player, QWidget* parent = nullptr);

    MediaTree& tree() const { return *m_tree; }
    MediaCover& cover() const { return *m_cover; }
    MediaPlayBar& playBar() const { return *m_playBar; }
    QComboBox& pathBox() const { return *m_path; }
    // What is wrong with the file; empty when nothing is.
    QString messageText() const;
    void setOptions(const MediaViewOptions& options, const MediaColors& colors);
    void setRecentPaths(const QStringList& paths);

signals:
    void pathEntered(const QString& path);
    void openRequested();

private:
    void enterPath();
    void showSide();

    const MediaSide m_side;
    MediaSession& m_session;
    QComboBox* m_path;
    QToolButton* m_open;
    QWidget* m_infoBar;
    QLabel* m_date;
    QLabel* m_size;
    QLabel* m_format;
    QLabel* m_message;
    MediaTree* m_tree;
    MediaCover* m_cover;
    MediaPlayBar* m_playBar;
};

} // namespace chrono_compare
