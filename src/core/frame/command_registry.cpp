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

// --- Version ------------------------------------------------------------
// command_registry.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

CommandRegistry& CommandRegistry::instance()
{
    static CommandRegistry registry;
    return registry;
}

void CommandRegistry::addTable(std::vector<Command> commands)
{
    for (Command& command : commands) {
        m_commands.push_back(std::make_unique<const Command>(std::move(command)));
    }
}

QList<const Command*> CommandRegistry::commandsFor(SessionType type) const
{
    QList<const Command*> found;
    for (const auto& command : m_commands) {
        if (command->belongsTo(type)) {
            found.append(command.get());
        }
    }
    return found;
}

const Command* CommandRegistry::find(SessionType type, const QString& id) const
{
    for (const auto& command : m_commands) {
        if (command->id == id && command->belongsTo(type)) {
            return command.get();
        }
    }
    return nullptr;
}

} // namespace chrono_compare
