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

#include "frame/session_view.h"
#include "mediacompare/media_find_panel.h"
#include "mediacompare/media_session.h"
#include "mediacompare/media_side_panel.h"
#include "mediaplay/sound_player.h"

#include <QHash>

#include <functional>

// --- Version ------------------------------------------------------------
// media_compare_view.h 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Plays the sound
// v0.2.25: Initial release

class QFrame;
class QSplitter;

namespace chrono_compare {

class MediaDetails;
class MessageStrip;

// Media Compare: the tags of two media files side by side. The files are only read.
class MediaCompareView : public SessionView
{
    Q_OBJECT

public:
    explicit MediaCompareView(FrameServices& services, QWidget* parent = nullptr);

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    void applyRecord(const SessionRecord& record) override;
    QList<StatusText> statusTexts() const override;

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    MediaSession& session() { return m_session; }
    SoundPlayer& player() { return m_player; }
    MediaSidePanel& panel(MediaSide side) const { return side == MediaSide::Left ? *m_left : *m_right; }
    MediaTree& tree(MediaSide side) const { return panel(side).tree(); }
    MediaFindPanel& findPanel() const { return *m_findPanel; }
    MediaDetails& details() const { return *m_details; }
    MediaSide activeSide() const { return m_activeSide; }
    // The place of the current item among the rows that are shown; -1 when there is none.
    int currentPlace() const;
    QString messageText() const;

protected:
    bool event(QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;

private:
    using Run = std::function<void(bool checked)>;
    struct CommandEntry
    {
        Run run;
        std::function<CommandState()> state;
    };
    void buildWidgets();
    void connectSide(MediaSide side);
    void connectPlayer();
    void add(const QString& id, Run run, std::function<CommandState()> state = {});
    void buildSessionCommands();
    void buildPlayCommands();
    void buildEditCommands();
    void buildSearchCommands();
    void buildViewCommands();
    void addOption(const QString& id, bool MediaViewOptions::*option);

    void showRows();
    void showCurrent();
    void showCovers(const MediaRow* current);
    void goToPlace(MediaSide side, int place);
    void goToDifference(bool forward);
    bool hasDifferences() const;
    void find(bool forward);
    void markImportant(bool important);
    bool isCurrentImportant() const;
    void copySelection();
    void showInfo();
    void showMenu(const QPoint& position);
    void setOptions(const MediaViewOptions& options);
    void applyOptions();
    void chooseFont();
    void changeFontSize(int change);

    // Files (media_compare_view_files.cpp)
    void openPaths(MediaSide side, const QStringList& paths);
    void browse(MediaSide side);
    void askAboutChange(MediaSide side);
    void compareUsing(SessionType type);
    void compareParents();
    void goToFiles(bool forward);
    void reportResult();
    void rememberPaths();

    MediaSession m_session;
    SoundPlayer m_player;
    MediaViewOptions m_options;
    MediaColors m_colors;
    MediaFilter m_filter = MediaFilter::All;
    MediaSide m_activeSide = MediaSide::Left;
    bool m_isFirstShown = true; // the rows of these files were not shown yet
    QHash<QString, CommandEntry> m_commands;

    QSplitter* m_splitter;
    MediaSidePanel* m_left;
    MediaSidePanel* m_right;
    MessageStrip* m_message;
    QFrame* m_busy;
    MediaFindPanel* m_findPanel;
    MediaDetails* m_details;
};

} // namespace chrono_compare
