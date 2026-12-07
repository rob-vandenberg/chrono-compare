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

#include "folders/folder_context_menu.h"

#include "frame/command_icon.h"
#include "frame/command_registry.h"
#include "frame/command_settings.h"
#include "frame/command_target.h"

#include <QKeySequence>
#include <QMenu>

#include <algorithm>

// --- Version ------------------------------------------------------------
// folder_context_menu.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

QString shortcutText(const CommandSettings& settings, SessionType type, const Command& command)
{
    const QStringList shortcuts = settings.shortcuts(type, command);
    if (shortcuts.isEmpty()) {
        return {};
    }
    return QLatin1Char('\t')
         + QKeySequence::fromString(shortcuts.first(), QKeySequence::PortableText).toString(QKeySequence::NativeText);
}

void addCommand(QMenu& menu, const Command& command, const CommandState& state, SessionType type,
                CommandTarget& target, const CommandSettings& settings, const QString& defaultCommand)
{
    if (command.kind == CommandKind::Submenu) {
        QMenu* submenu = menu.addMenu(commandText(command.caption));
        submenu->setEnabled(state.enabled);
        target.fillCommandMenu(command.id, *submenu);
        return;
    }
    QString text = state.caption.isEmpty() ? commandText(command.caption) : state.caption;
    if (!text.contains(QLatin1Char('\t'))) {
        // Only shown: the window's own action has the key.
        text += shortcutText(settings, type, command);
    }
    QAction* action = menu.addAction(artIcon(state.iconName.isEmpty() ? command.iconName : state.iconName), text);
    action->setEnabled(state.enabled);
    if (command.kind == CommandKind::Toggle) {
        action->setCheckable(true);
        action->setChecked(state.checked);
    }
    if (command.id == defaultCommand) {
        menu.setDefaultAction(action);
    }
    QObject::connect(action, &QAction::triggered, &menu, [id = command.id, &target](bool checked) {
        target.runCommand(id, checked);
    });
}

} // namespace

void fillMenuFromCommands(QMenu& menu, const char* menuBarMenu, SessionType type, CommandTarget& target,
                          const CommandSettings& settings, const QString& defaultCommand)
{
    QList<const Command*> commands;
    for (const Command* command : CommandRegistry::instance().commandsFor(type)) {
        if (settings.isInMenu(type, *command)
            && QByteArrayView(command->menuPath.front()) == QByteArrayView(menuBarMenu)) {
            commands.append(command);
        }
    }
    std::ranges::stable_sort(commands, {}, [](const Command* command) { return command->menuPosition; });
    QHash<QByteArray, QMenu*> submenus;
    int group = -1;
    for (const Command* command : std::as_const(commands)) {
        const CommandState state = target.commandState(command->id).value_or(CommandState{.enabled = false});
        if (!state.visible) {
            continue;
        }
        if (group >= 0 && group != command->menuPosition / 100) {
            menu.addSeparator();
        }
        group = command->menuPosition / 100;
        QMenu* place = &menu;
        if (command->menuPath.size() > 1) {
            const QByteArray name(command->menuPath.at(1));
            if (!submenus.contains(name)) {
                submenus.insert(name, menu.addMenu(commandText(name.constData())));
            }
            place = submenus.value(name);
        }
        addCommand(*place, *command, state, type, target, settings, defaultCommand);
    }
}

} // namespace chrono_compare
