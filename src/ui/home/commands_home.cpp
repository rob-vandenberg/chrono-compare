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

#include "frame/command_registry.h"
#include "home/home_command_ids.h"

// --- Version ------------------------------------------------------------
// commands_home.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

// The commands of the Home view, next to the common ones.
std::vector<Command> homeCommands()
{
    return {
        {.id = home_command_ids::showManagement,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Show Session Management"),
         .description = QT_TRANSLATE_NOOP("Commands", "Shows or hides management panel."),
         .sessionTypes = {SessionType::Home},
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 100},
        {.id = home_command_ids::maximizeManagement,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Maximize Session Management"),
         .description = QT_TRANSLATE_NOOP("Commands", "Maximizes or restores down management panel."),
         .sessionTypes = {SessionType::Home},
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 110},
        {.id = home_command_ids::showWebResources,
         .caption = QT_TRANSLATE_NOOP("Commands", "Show &Web Resources"),
         .description = QT_TRANSLATE_NOOP("Commands", "Shows or hides web panel."),
         .sessionTypes = {SessionType::Home},
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 120},
    };
}

const CommandTableRegistrar registrar(homeCommands());

} // namespace

} // namespace chrono_compare
