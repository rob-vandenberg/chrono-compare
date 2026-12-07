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

#include "sessions/workspace.h"

#include <QObject>

// --- Version ------------------------------------------------------------
// workspace_commands.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

class MainWindow;
class WindowManager;
class WorkspaceStore;

// Load Workspace, Save Workspace As and Manage Workspaces, the shortcuts of
// workspaces, and the one saved at exit.
class WorkspaceCommands : public QObject
{
    Q_OBJECT

public:
    WorkspaceCommands(WindowManager& windows, WorkspaceStore& store, QObject* parent = nullptr);

    void save(const QString& name);
    // Closes every window, with the usual questions, and opens those of the workspace.
    void load(const QString& name);
    // Opens its windows next to what is open; false when there is none of that name or it is empty.
    bool open(const QString& name);

private:
    void askSave(MainWindow* window);
    void manage(MainWindow* window);
    void saveAtExit();
    void updateShortcuts(MainWindow* window);

    WindowManager& m_windows;
    WorkspaceStore& m_store;
};

} // namespace chrono_compare
