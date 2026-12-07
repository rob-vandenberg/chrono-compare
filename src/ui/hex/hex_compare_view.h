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
#include "hex/hex_editor.h"
#include "hex/hex_finder.h"
#include "hex/hex_view_options.h"

#include <functional>

// --- Version ------------------------------------------------------------
// hex_compare_view.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.15: Tells its result; the files with differences one after the other
// v0.0.14: Joined to the session settings; a notice in the status bar
// v0.0.11: Initial release

class QFrame;
class QLabel;
class QSplitter;

namespace chrono_compare {

class HexFindPanel;
class HexSidePanel;
class HexThumbnail;

// A Hex Compare: two files, byte by byte.
class HexCompareView : public SessionView
{
    Q_OBJECT

public:
    explicit HexCompareView(FrameServices& services, QWidget* parent = nullptr);

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    // Takes over edited settings without losing edits of the files.
    void applyRecord(const SessionRecord& record) override;

    QList<StatusText> statusTexts() const override;
    bool isModified() const override { return m_session.isModified(); }

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    HexSession& session() { return m_session; }
    HexCursor& cursor() { return m_cursor; }
    HexEditor& editor() { return m_editor; }
    HexFindPanel& findPanel() const { return *m_findPanel; }
    HexSidePanel& panel(HexSide side) const { return side == HexSide::Left ? *m_left : *m_right; }
    QString messageText() const;

protected:
    CloseAnswer saveBeforeClose() override;
    bool event(QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;

private:
    using Run = std::function<void(bool checked)>;
    void buildWidgets();
    void connectSession();
    void buildCommands();
    void buildSessionCommands();
    void buildFileCommands();
    void buildEditCommands();
    void buildSearchCommands();
    void buildViewCommands();
    void add(const QString& id, Run run, std::function<CommandState()> state = {});

    // Files (hex_compare_view_files.cpp)
    void openPath(HexSide side, const QString& path);
    void openPaths(HexSide side, const QStringList& paths);
    void browse(HexSide side);
    void openClipboard(HexSide side);
    void reload();
    // Asks to save what is edited on these sides, and goes on once nothing would be lost.
    void askToSave(const QList<HexSide>& sides, const std::function<void()>& then);
    // False: the person chose no name.
    bool save(HexSide side, bool underNewName);
    void saveUsingProfile(HexSide side, const QString& path);
    void saved(HexSide side, const QString& path, const FileError& error);
    void startSaves(const QList<HexSide>& sides, const std::function<void(bool)>& done);
    void finishSaves(bool done);
    void reportResult();
    void goToFiles(bool forward);
    void askAboutChange(HexSide side);
    void compareUsing(SessionType type);
    void compareParents();
    void rememberPaths();
    void applyFormat(std::optional<HexSide> side, const QString& id);

    void goToDifference(bool forward);
    void goTo();
    void showInfo();
    void showMessage(const QString& text);
    void setOptions(const HexViewOptions& options);
    void applyOptions();
    void updateRowLength();
    void showEditMenu(const QPoint& position);
    void fillValues(QMenu& menu, bool littleEndian);
    void fillFormats(QMenu& menu);
    void chooseFont();

    HexSession m_session;
    HexCursor m_cursor;
    HexEditor m_editor;
    HexFinder m_finder;
    HexViewOptions m_options;

    struct CommandEntry
    {
        Run run;
        std::function<CommandState()> state;
    };
    QHash<QString, CommandEntry> m_commands;

    HexThumbnail* m_thumbnail;
    QSplitter* m_splitter;
    HexSidePanel* m_left;
    HexSidePanel* m_right;
    HexFindPanel* m_findPanel;
    QFrame* m_messagePanel;
    QLabel* m_message;
    QFrame* m_busyPanel;

    QList<HexSide> m_savesLeft;
    std::function<void(bool)> m_savesDone;
    qint64 m_rowAfterReload = -1;
    QString m_notice; // in the status bar, until the cursor moves
};

} // namespace chrono_compare
