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

#include <QString>

// --- Version ------------------------------------------------------------
// command_ids.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Help holds three commands: the support page, Keyboard shortcuts and About
// v0.0.5: Initial release

// The ids of the commands every view or every session has; a session type
// keeps the ids of its own commands with its own table.
namespace chrono_compare::command_ids {

inline const QString newSession = QStringLiteral("session.new");
inline const QString newTab = QStringLiteral("session.new-tab");
inline const QString newWindow = QStringLiteral("session.new-window");
inline const QString openSession = QStringLiteral("session.open");
inline const QString loadWorkspace = QStringLiteral("session.load-workspace");
inline const QString manageWorkspaces = QStringLiteral("session.manage-workspaces");
inline const QString saveWorkspaceAs = QStringLiteral("session.save-workspace-as");
inline const QString closeTab = QStringLiteral("session.close-tab");
inline const QString exit = QStringLiteral("session.exit");
inline const QString nextTab = QStringLiteral("view.next-tab");
inline const QString previousTab = QStringLiteral("view.previous-tab");

inline const QString home = QStringLiteral("session.home");
inline const QString saveSession = QStringLiteral("session.save");
inline const QString saveSessionAs = QStringLiteral("session.save-as");
inline const QString sessionSettings = QStringLiteral("session.settings");
inline const QString sessionLocked = QStringLiteral("session.locked");
inline const QString clearSession = QStringLiteral("session.clear");
inline const QString toolbar = QStringLiteral("view.toolbar");

inline const QString options = QStringLiteral("tools.options");
inline const QString fileFormats = QStringLiteral("tools.file-formats");
inline const QString profiles = QStringLiteral("tools.profiles");
inline const QString exportSettings = QStringLiteral("tools.export-settings");
inline const QString importSettings = QStringLiteral("tools.import-settings");
inline const QString restoreFactoryDefaults = QStringLiteral("tools.restore-factory-defaults");
inline const QString saveSnapshot = QStringLiteral("tools.save-snapshot");
inline const QString editTextFile = QStringLiteral("tools.edit-text-file");
inline const QString viewPatch = QStringLiteral("tools.view-patch");

inline const QString supportPage = QStringLiteral("help.support-page");
inline const QString keyboardShortcuts = QStringLiteral("help.keyboard-shortcuts");
inline const QString about = QStringLiteral("help.about");

} // namespace chrono_compare::command_ids
