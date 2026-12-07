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

#include "frame/command_settings.h"

#include <QSettings>

#include <utility>

// --- Version ------------------------------------------------------------
// command_settings.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Several changes at once
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

constexpr const char* largeButtonsKey = "commands/large-toolbar-buttons";

QString typeKey(SessionType type, const char* what)
{
    return QStringLiteral("commands/%1/%2").arg(sessionTypeId(type), QLatin1String(what));
}

} // namespace

CommandSettings::CommandSettings(const CommandRegistry& registry, std::unique_ptr<QSettings> settings, QObject* parent)
    : QObject(parent)
    , m_registry(registry)
    , m_settings(std::move(settings))
{
}

CommandSettings::~CommandSettings() = default;

QString CommandSettings::key(SessionType type, const Command& command, const char* what) const
{
    return QStringLiteral("commands/%1/%2/%3").arg(sessionTypeId(type), command.id, QLatin1String(what));
}

// A value equal to the standard is not kept, so a later version's standard still reaches the person.
void CommandSettings::store(const QString& key, const QVariant& value, const QVariant& standard)
{
    if (value == standard) {
        m_settings->remove(key);
    } else {
        m_settings->setValue(key, value);
    }
    noteChanged();
}

void CommandSettings::noteChanged()
{
    if (m_changing) {
        m_changedMeanwhile = true;
    } else {
        emit changed();
    }
}

void CommandSettings::beginChanges()
{
    m_changing = true;
}

void CommandSettings::endChanges()
{
    m_changing = false;
    if (std::exchange(m_changedMeanwhile, false)) {
        emit changed();
    }
}

bool CommandSettings::isInMenu(SessionType type, const Command& command) const
{
    return !command.menuPath.empty() && m_settings->value(key(type, command, "menu"), command.inMenu).toBool();
}

void CommandSettings::setInMenu(SessionType type, const Command& command, bool shown)
{
    store(key(type, command, "menu"), shown, command.inMenu);
}

bool CommandSettings::defaultOnToolbar(SessionType type, const Command& command) const
{
    return command.isDisplayFilter() ? command.displayFilterModes.contains(displayFilterMode(type)) : command.onToolbar;
}

bool CommandSettings::isOnToolbar(SessionType type, const Command& command) const
{
    return command.toolbarPosition != 0
        && m_settings->value(key(type, command, "toolbar"), defaultOnToolbar(type, command)).toBool();
}

void CommandSettings::setOnToolbar(SessionType type, const Command& command, bool shown)
{
    store(key(type, command, "toolbar"), shown, defaultOnToolbar(type, command));
}

QStringList CommandSettings::shortcuts(SessionType type, const Command& command) const
{
    return m_settings->value(key(type, command, "shortcuts"), command.shortcuts).toStringList();
}

void CommandSettings::setShortcuts(SessionType type, const Command& command, const QStringList& shortcuts)
{
    store(key(type, command, "shortcuts"), shortcuts, command.shortcuts);
}

void CommandSettings::resetShortcuts(SessionType type, const Command& command)
{
    m_settings->remove(key(type, command, "shortcuts"));
    noteChanged();
}

const Command* CommandSettings::commandWithShortcut(SessionType type, const QString& shortcut) const
{
    for (const Command* command : m_registry.commandsFor(type)) {
        if (shortcuts(type, *command).contains(shortcut, Qt::CaseInsensitive)) {
            return command;
        }
    }
    return nullptr;
}

void CommandSettings::reassignShortcut(SessionType type, const Command& command, const QString& shortcut)
{
    const Command* previous = commandWithShortcut(type, shortcut);
    if (previous == &command) {
        return;
    }
    if (previous != nullptr) {
        QStringList remaining = shortcuts(type, *previous);
        remaining.removeIf([&](const QString& each) { return each.compare(shortcut, Qt::CaseInsensitive) == 0; });
        setShortcuts(type, *previous, remaining);
    }
    setShortcuts(type, command, shortcuts(type, command) << shortcut);
}

DisplayFilterMode CommandSettings::displayFilterMode(SessionType type) const
{
    const QString mode = m_settings->value(typeKey(type, "display-filter-mode")).toString();
    if (mode == QLatin1String("favorites")) {
        return DisplayFilterMode::Favorites;
    }
    return mode == QLatin1String("toggles") ? DisplayFilterMode::Toggles : DisplayFilterMode::DropDown;
}

void CommandSettings::setDisplayFilterMode(SessionType type, DisplayFilterMode mode)
{
    for (const Command* command : m_registry.commandsFor(type)) {
        if (command->isDisplayFilter()) {
            m_settings->remove(key(type, *command, "toolbar"));
        }
    }
    const char* name = mode == DisplayFilterMode::Favorites ? "favorites"
                     : mode == DisplayFilterMode::Toggles   ? "toggles"
                                                            : "dropdown";
    store(typeKey(type, "display-filter-mode"), QString::fromLatin1(name), QStringLiteral("dropdown"));
}

bool CommandSettings::hasCustomDisplayFilters(SessionType type) const
{
    for (const Command* command : m_registry.commandsFor(type)) {
        if (command->isDisplayFilter() && isOnToolbar(type, *command) != defaultOnToolbar(type, *command)) {
            return true;
        }
    }
    return false;
}

bool CommandSettings::isToolbarVisible(SessionType type) const
{
    return m_settings->value(typeKey(type, "toolbar-visible"), true).toBool();
}

void CommandSettings::setToolbarVisible(SessionType type, bool visible)
{
    store(typeKey(type, "toolbar-visible"), visible, true);
}

bool CommandSettings::hasLargeToolbarButtons() const
{
    return m_settings->value(QLatin1String(largeButtonsKey), true).toBool();
}

void CommandSettings::setLargeToolbarButtons(bool large)
{
    store(QLatin1String(largeButtonsKey), large, true);
}

} // namespace chrono_compare
