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

#include "frame/session_type.h"

// --- Version ------------------------------------------------------------
// folder_context_menu.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QMenu;
class QString;

namespace chrono_compare {

class CommandSettings;
class CommandTarget;

// Fills a menu with what one menu of the menu bar holds for a session type, as it stands now.
void fillMenuFromCommands(QMenu& menu, const char* menuBarMenu, SessionType type, CommandTarget& target,
                          const CommandSettings& settings, const QString& defaultCommand);

} // namespace chrono_compare
