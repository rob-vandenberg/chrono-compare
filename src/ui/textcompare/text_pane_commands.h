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

#include "frame/command_target.h"
#include "frame/session_type.h"
#include "text/text_pane.h"

#include <QString>

#include <functional>

class QMenu;

// --- Version ------------------------------------------------------------
// text_pane_commands.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

// The commands that act on a pane, whatever the view around it is.
namespace chrono_compare {

// Nothing, and false: not a command of a pane. They are the clipboard, undo,
// deleting, indenting, converting the file and the bookmarks of the pane.
std::optional<CommandState> paneCommandState(const TextPane& pane, const QString& id);
bool runPaneCommand(TextPane& pane, const QString& id);

// The number behind the id of a bookmark command; -1: another command.
int bookmarkNumber(const QString& id, const QString& start);

// A menu of the commands of a view in groups, for its context menus. Submenu
// commands are filled by the target.
QMenu* createContextMenu(QWidget* parent, CommandTarget& target, SessionType type, const QList<QStringList>& groups,
                         const std::function<void()>& afterwards);

} // namespace chrono_compare
