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

#include <memory>
#include <vector>

// --- Version ------------------------------------------------------------
// command_registry.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

// The one list of commands behind the menus, the toolbars and the shortcuts.
class CommandRegistry
{
public:
    static CommandRegistry& instance();

    void addTable(std::vector<Command> commands);

    // The commands of a view, in the order they were added.
    QList<const Command*> commandsFor(SessionType type) const;

    const Command* find(SessionType type, const QString& id) const;

private:
    // Pointers are handed out, so a command never moves.
    std::vector<std::unique_ptr<const Command>> m_commands;
};

// Adds a table from the file of a session type:
//   static const CommandTableRegistrar registrar({ {.id = ..., .caption = ...}, ... });
class CommandTableRegistrar
{
public:
    explicit CommandTableRegistrar(std::vector<Command> commands)
    {
        CommandRegistry::instance().addTable(std::move(commands));
    }
};

} // namespace chrono_compare
