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

#include "sessions/running_program.h"

#include <QPointer>

#include <functional>
#include <memory>

// --- Version ------------------------------------------------------------
// program.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: The update function and the Help commands
// v0.2.32: Remote services
// v0.2.31: Archives and snapshots
// v0.0.9: Initial release

namespace chrono_compare {

class Appearance;
class FileSessionStore;
class HelpCommands;
class MainWindow;
class SessionCommands;
class PlaceServices;
class RemoteServices;
class SettingsWindow;
class UpdateOffers;
class Updater;
class WindowManager;
class WorkspaceCommands;
class WorkspaceStore;

// The whole running program: the stores on disk, the windows, and the
// commands that belong to all of it.
class Program : public QObject
{
    Q_OBJECT

public:
    // An empty settings file is the person's own.
    explicit Program(const QString& settingsFolder, const QString& settingsFile = {});
    ~Program() override;

    // Opens what this start asks for, once the settings files are read: the sessions of the arguments, else the
    // workspace of the options, else the Home view.
    void start(const ProgramStart& start);
    // A second start of the program, handed over.
    void startAgain(const ProgramStart& start);

    // Takes the arguments of a start; the command line of step 25 puts itself here. Until then arguments that are
    // paths open the session that fits them.
    using ArgumentsHandler = std::function<void(const ProgramStart& start)>;
    void setArgumentsHandler(ArgumentsHandler handler) { m_argumentsHandler = std::move(handler); }

    SettingsWindow* showSettings(MainWindow* window, const QString& section = {});

    WindowManager& windows() { return *m_windows; }
    FileSessionStore& sessions() { return *m_sessions; }
    WorkspaceStore& workspaces() { return *m_workspaces; }
    WorkspaceCommands& workspaceCommands() { return *m_workspaceCommands; }
    SessionCommands& sessionCommands() { return *m_sessionCommands; }
    Appearance& appearance() { return *m_appearance; }
    Updater& updater() { return *m_updater; }
    UpdateOffers& updateOffers() { return *m_updateOffers; }
    HelpCommands& help() { return *m_help; }

private:
    void startWhenLoaded();
    void openPaths(const ProgramStart& start);
    void showProblem(const QString& problem);

    std::unique_ptr<WorkspaceStore> m_workspaces;
    std::unique_ptr<WindowManager> m_windows;
    FileSessionStore* m_sessions = nullptr; // the window manager's
    std::unique_ptr<Appearance> m_appearance;
    std::unique_ptr<PlaceServices> m_placeServices;
    std::unique_ptr<RemoteServices> m_remoteServices;
    std::unique_ptr<SessionCommands> m_sessionCommands;
    std::unique_ptr<WorkspaceCommands> m_workspaceCommands;
    std::unique_ptr<Updater> m_updater;
    UpdateOffers* m_updateOffers = nullptr; // the updater's
    std::unique_ptr<HelpCommands> m_help;
    ArgumentsHandler m_argumentsHandler;
    ProgramStart m_start;
    bool m_waiting = false;
    QPointer<SettingsWindow> m_settingsWindow;
};

} // namespace chrono_compare
