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


#include "settings/staged_commands.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// staged_commands.cpp 0.3.38

// --- Version history ----------------------------------------------------
// v0.3.38: Each settings page keeps and restores only its own part
// v0.0.9: Initial release

namespace chrono_compare {

StagedCommands::StagedCommands(const CommandRegistry& registry, CommandSettings& settings)
    : m_registry(registry)
    , m_settings(settings)
{
    load();
}

void StagedCommands::load()
{
    m_states.clear();
    for (const SessionType type : allSessionTypes()) {
        m_modes.insert(type, m_settings.displayFilterMode(type));
        for (const Command* command : commands(type)) {
            m_states.insert({type, command}, {.inMenu = m_settings.isInMenu(type, *command),
                                              .onToolbar = m_settings.isOnToolbar(type, *command),
                                              .shortcuts = m_settings.shortcuts(type, *command)});
        }
    }
}

void StagedCommands::apply(StagedPart part)
{
    m_settings.beginChanges();
    for (const SessionType type : allSessionTypes()) {
        if (part == StagedPart::Placement && displayFilterMode(type) != m_settings.displayFilterMode(type)) {
            m_settings.setDisplayFilterMode(type, displayFilterMode(type));
        }
        for (const Command* command : commands(type)) {
            const State wanted = state(type, command);
            if (part == StagedPart::Shortcuts) {
                if (wanted.shortcuts != m_settings.shortcuts(type, *command)) {
                    m_settings.setShortcuts(type, *command, wanted.shortcuts);
                }
                continue;
            }
            if (!command->menuPath.empty() && wanted.inMenu != m_settings.isInMenu(type, *command)) {
                m_settings.setInMenu(type, *command, wanted.inMenu);
            }
            if (command->toolbarPosition != 0 && wanted.onToolbar != m_settings.isOnToolbar(type, *command)) {
                m_settings.setOnToolbar(type, *command, wanted.onToolbar);
            }
        }
    }
    m_settings.endChanges();
}

void StagedCommands::showDefaults(StagedPart part)
{
    for (const SessionType type : allSessionTypes()) {
        if (part == StagedPart::Placement) {
            m_modes.insert(type, DisplayFilterMode::DropDown);
        }
        for (const Command* command : commands(type)) {
            State& now = m_states[{type, command}];
            const State standardState = standard(type, command);
            if (part == StagedPart::Shortcuts) {
                now.shortcuts = standardState.shortcuts;
            } else {
                now.inMenu = standardState.inMenu;
                now.onToolbar = standardState.onToolbar;
            }
        }
    }
}

StagedCommands::State StagedCommands::state(SessionType type, const Command* command) const
{
    return m_states.value({type, command});
}

void StagedCommands::setState(SessionType type, const Command* command, const State& state)
{
    m_states.insert({type, command}, state);
    if (!command->sessionTypes.isEmpty()) {
        return;
    }
    for (const SessionType each : allSessionTypes()) {
        m_states.insert({each, command}, state);
    }
}

StagedCommands::State StagedCommands::standard(SessionType type, const Command* command) const
{
    const bool onToolbar = command->isDisplayFilter() ? command->displayFilterModes.contains(displayFilterMode(type))
                                                      : command->onToolbar;
    return {.inMenu = !command->menuPath.empty() && command->inMenu,
            .onToolbar = command->toolbarPosition != 0 && onToolbar,
            .shortcuts = command->shortcuts};
}

const Command* StagedCommands::commandWithShortcut(SessionType type, const QString& shortcut,
                                                   const Command* except) const
{
    for (const Command* command : commands(type)) {
        if (command != except && state(type, command).shortcuts.contains(shortcut, Qt::CaseInsensitive)) {
            return command;
        }
    }
    return nullptr;
}

bool StagedCommands::hasDisplayFilters(SessionType type) const
{
    const QList<const Command*> all = commands(type);
    return std::ranges::any_of(all, &Command::isDisplayFilter);
}

void StagedCommands::setDisplayFilterMode(SessionType type, DisplayFilterMode mode)
{
    m_modes.insert(type, mode);
    for (const Command* command : commands(type)) {
        if (command->isDisplayFilter()) {
            m_states[{type, command}].onToolbar = standard(type, command).onToolbar;
        }
    }
}

bool StagedCommands::hasCustomDisplayFilters(SessionType type) const
{
    const QList<const Command*> all = commands(type);
    return std::ranges::any_of(all, [this, type](const Command* command) {
        return command->isDisplayFilter()
            && state(type, command).onToolbar != standard(type, command).onToolbar;
    });
}

} // namespace chrono_compare
