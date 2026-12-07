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

#include <QMap>

// --- Version ------------------------------------------------------------
// staged_commands.h 0.3.38

// --- Version history ----------------------------------------------------
// v0.3.38: Each settings page keeps and restores only its own part
// v0.0.9: Initial release

namespace chrono_compare {

// The part of the commands a settings page changes: where they stand (menus, toolbar, display filter mode) or
// their shortcuts. Each page keeps only its own part, so the other page's changes are never overwritten.
enum class StagedPart { Placement, Shortcuts };

// What the person is changing about the commands, before it is kept.
class StagedCommands
{
public:
    StagedCommands(const CommandRegistry& registry, CommandSettings& settings);

    struct State
    {
        bool inMenu = false;
        bool onToolbar = false;
        QStringList shortcuts{};
        bool operator==(const State&) const = default;
    };

    void load();
    void apply(StagedPart part);
    void showDefaults(StagedPart part);

    QList<const Command*> commands(SessionType type) const { return m_registry.commandsFor(type); }
    State state(SessionType type, const Command* command) const;
    // A command of all views changes in all of them.
    void setState(SessionType type, const Command* command, const State& state);
    State standard(SessionType type, const Command* command) const;
    const Command* commandWithShortcut(SessionType type, const QString& shortcut, const Command* except) const;

    bool hasDisplayFilters(SessionType type) const;
    DisplayFilterMode displayFilterMode(SessionType type) const { return m_modes.value(type); }
    void setDisplayFilterMode(SessionType type, DisplayFilterMode mode);
    bool hasCustomDisplayFilters(SessionType type) const;

private:
    using Key = std::pair<SessionType, const Command*>;

    const CommandRegistry& m_registry;
    CommandSettings& m_settings;
    QMap<Key, State> m_states;
    QMap<SessionType, DisplayFilterMode> m_modes;
};

} // namespace chrono_compare
