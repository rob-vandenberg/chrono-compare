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

#include "frame/command.h"

#include <vector>

// --- Version ------------------------------------------------------------
// text_command_tables.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

// The commands of the Text Compare view with these ids, for another view of
// text: the same menus, shortcuts and texts. None of them is on the toolbar.
std::vector<Command> textCommandsFor(SessionType type, const QStringList& ids);

// The ids of the bookmark commands.
QStringList bookmarkCommandIds();

// A command of the list, to be changed.
Command& commandIn(std::vector<Command>& commands, const QString& id);

// Puts a command on the toolbar.
void putOnToolbar(Command& command, const char* caption, int position, bool shown = true);

} // namespace chrono_compare
