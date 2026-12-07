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

#include "frame/command_settings.h"
#include "frame/command_target.h"
#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/tab_options.h"

#include <QHash>
#include <QObject>

#include <functional>
#include <memory>

// --- Version ------------------------------------------------------------
// window_manager.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: exitCancelled, for the restart after an update
// v0.0.9: Workspaces, program menus and the check before closing
// v0.0.5: Initial release

class QSettings;

namespace chrono_compare {

class MainWindow;

// The program around the windows: opens, moves and closes them, and holds
// what they share.
class WindowManager : public QObject, public FrameServices
{
    Q_OBJECT

public:
    // Where the settings are kept; an empty name is the person's own settings. A null store is one in memory.
    explicit WindowManager(const QString& settingsFile = {}, std::unique_ptr<SessionStore> store = nullptr);
    ~WindowManager() override;

    // Opens a window with the Home view.
    MainWindow* openWindow();
    void openHome(MainWindow* window);
    // Opens a window with these sessions; with the Home view when none of their types is built.
    MainWindow* openWindow(const QList<SessionRecord>& records, int current, const QByteArray& geometry);
    MainWindow* windowOf(const SessionView* view) const;
    // To a new window when there is none given.
    void moveView(SessionView* view, MainWindow* window);
    QList<MainWindow*> windows() const { return m_windows; }
    void exit();
    // Closes every window open now after open() opened others; nothing happens when one may not close.
    void replaceWindows(const std::function<void()>& open);

    SessionView* openSession(const SessionRecord& record, SessionOrigin origin, SessionView* requester) override;
    SessionStore& sessionStore() override { return *m_store; }
    QSettings& settings() override { return *m_settings; }
    CommandSettings& commandSettings() override { return *m_commandSettings; }
    FileSessionTypeChooser fileSessionTypeChooser() const override { return m_fileSessionTypeChooser; }
    void setFileSessionTypeChooser(FileSessionTypeChooser chooser) { m_fileSessionTypeChooser = std::move(chooser); }

    // A command that is the whole program's (Options, About); registered once it is built.
    using ProgramCommand = std::function<void(MainWindow* window)>;
    using ProgramCommandState = std::function<CommandState(MainWindow* window)>;
    using ProgramMenu = std::function<void(MainWindow* window, QMenu& menu)>;
    // Without a state the command can always be used.
    void setProgramCommand(const QString& id, ProgramCommand command, ProgramCommandState state = {});
    // Fills the menu of a submenu command.
    void setProgramMenu(const QString& id, ProgramMenu menu) { m_programMenus.insert(id, menu); }
    std::optional<CommandState> programCommandState(const QString& id, MainWindow* window) const;
    bool fillProgramMenu(const QString& id, MainWindow* window, QMenu& menu);
    bool runProgramCommand(const QString& id, MainWindow* window);

    const TabOptions& tabOptions() const { return m_tabOptions; }
    void setTabOptions(const TabOptions& options);

    // For the windows themselves.
    void windowClosed(MainWindow* window);
    // The last tab of a window is about to go, and the window with it.
    void windowEmptying(const MainWindow* window);
    // False when the person wants to keep a view open after all.
    bool mayClose(SessionView* view) const { return !m_closeCheck || m_closeCheck(view); }
    // Asked after the view itself said that it may close.
    void setCloseCheck(std::function<bool(SessionView*)> check) { m_closeCheck = std::move(check); }
    void keepAutoSaved(const SessionView& view);
    void forgetCloseAnswers();

signals:
    void windowCreated(chrono_compare::MainWindow* window);
    // The last window is about to close; the windows are still whole.
    void exiting();
    // A close that was asked for ended with the person keeping a view or a window open.
    void exitCancelled();

private:
    MainWindow* createWindow();
    void noteExiting();
    std::unique_ptr<QSettings> createSettings() const;

    const QString m_settingsFile;
    std::unique_ptr<QSettings> m_settings;
    std::unique_ptr<SessionStore> m_store;
    std::unique_ptr<CommandSettings> m_commandSettings;
    TabOptions m_tabOptions;
    FileSessionTypeChooser m_fileSessionTypeChooser;
    QHash<QString, ProgramCommand> m_programCommands;
    QHash<QString, ProgramCommandState> m_programCommandStates;
    QHash<QString, ProgramMenu> m_programMenus;
    std::function<bool(SessionView*)> m_closeCheck;
    bool m_exitConfirmed = false;
    bool m_exitNoted = false;
    QList<MainWindow*> m_windows; // the last one is the latest
};

} // namespace chrono_compare
