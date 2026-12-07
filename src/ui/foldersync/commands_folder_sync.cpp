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

#include "folders/commands_folder_compare.h"
#include "folders/folder_command_ids.h"
#include "foldersync/sync_command_ids.h"
#include "frame/command_registry.h"

#include <QHash>

// --- Version ------------------------------------------------------------
// commands_folder_sync.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

namespace {

namespace ids = folder_command_ids;
namespace own = sync_command_ids;

// Where a command of Folder Compare stands here: its place in the menu, and whether it is on the toolbar.
struct Place
{
    int menuPosition = 0;
    bool onToolbar = false;
    const char* caption = nullptr;
};

QHash<QString, Place> places()
{
    QHash<QString, Place> result{
        {ids::swap, {400}},
        {ids::info, {500, false, QT_TRANSLATE_NOOP("Commands", "Folder Sync &Info")}},
        {ids::compareParentFolders, {610}},
        {ids::open, {200}},
        {ids::openSubfolders, {210}},
        {ids::closeSubfolders, {220}},
        {ids::setAsBase, {230}},
        {ids::setAsBaseOnOtherSide, {240}},
        {ids::openInNewView, {250}},
        {ids::openWith, {260}},
        {ids::exclude, {300}},
        {ids::copyFilename, {310}},
        {ids::refreshSelection, {320}},
        {ids::expandAll, {100, true}},
        {ids::collapseAll, {101, true}},
        {ids::selectAll, {102, true}},
        {ids::invertSelection, {110}},
        {ids::refresh, {111, true}},
        {ids::fullRefresh, {112}},
        {ids::stop, {113, true}},
        {ids::findFilename, {102}},
        {ids::findNextFilename, {103}},
        {ids::findPreviousFilename, {104}},
        {ids::ignoreUnimportant, {300, true}},
        {ids::suppressFilters, {310, true}},
        {ids::legend, {910}},
        {ids::log, {980}},
    };
    return result;
}

Command made(const QString& id, const char* caption, const char* description, const char* menu, int position,
             const char* icon, const char* shortcut = "")
{
    Command command;
    command.id = id;
    command.caption = caption;
    command.description = description;
    command.sessionTypes = {SessionType::FolderSync};
    command.menuPath = {menu};
    command.menuPosition = position;
    command.iconName = QString::fromLatin1(icon);
    if (*shortcut != '\0') {
        command.shortcuts = {QString::fromLatin1(shortcut)};
    }
    return command;
}

std::vector<Command> folderSyncCommands()
{
    std::vector<Command> commands;
    const QHash<QString, Place> taken = places();
    for (Command command : folderCompareCommands()) {
        const bool isColumn = command.id.startsWith(ids::column.left(ids::column.size() - 2));
        const auto place = taken.constFind(command.id);
        if (place == taken.constEnd() && !isColumn) {
            continue;
        }
        command.sessionTypes = {SessionType::FolderSync};
        if (!isColumn) {
            command.menuPosition = place->menuPosition;
            command.onToolbar = place->onToolbar;
            command.caption = place->caption != nullptr ? place->caption : command.caption;
        }
        commands.push_back(command);
    }
    const auto choice = [&commands](const QString& id, const char* caption, const char* description, int position,
                                    const char* icon) {
        commands.push_back(made(id, caption, description, menus::actions, position, icon));
        commands.back().kind = CommandKind::Toggle;
    };
    choice(own::leaveAlone, QT_TRANSLATE_NOOP("Commands", "&Leave Alone"),
           QT_TRANSLATE_NOOP("Commands", "Changes sync operation to leave alone."), 100, "sync-leave-alone");
    choice(own::copyRightToLeft, QT_TRANSLATE_NOOP("Commands", "Copy &Right to Left"),
           QT_TRANSLATE_NOOP("Commands", "Changes sync operation to copy right to left."), 101, "sync-copy-left");
    choice(own::copyLeftToRight, QT_TRANSLATE_NOOP("Commands", "&Copy Left to Right"),
           QT_TRANSLATE_NOOP("Commands", "Changes sync operation to copy left to right."), 102, "sync-copy-right");
    choice(own::deleteLeft, QT_TRANSLATE_NOOP("Commands", "&Delete Left"),
           QT_TRANSLATE_NOOP("Commands", "Changes sync operation to delete left."), 103, "sync-delete");
    choice(own::deleteRight, QT_TRANSLATE_NOOP("Commands", "D&elete Right"),
           QT_TRANSLATE_NOOP("Commands", "Changes sync operation to delete right."), 104, "sync-delete");
    commands.push_back(made(own::runSync, QT_TRANSLATE_NOOP("Commands", "Sync &Now"),
                            QT_TRANSLATE_NOOP("Commands", "Performs all sync actions."), menus::session, 510,
                            "sync-run"));
    commands.push_back(made(own::compareBaseFolders, QT_TRANSLATE_NOOP("Commands", "Compare &Base Folders"),
                            QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Compare session based on the current "
                                                          "base folders."),
                            menus::session, 600, "session-folder-compare"));
    commands.push_back(made(own::nextConflict, QT_TRANSLATE_NOOP("Commands", "&Next Conflict"),
                            QT_TRANSLATE_NOOP("Commands", "Positions at next conflict."), menus::search, 100,
                            "folder-next", "Ctrl+N"));
    commands.push_back(made(own::previousConflict, QT_TRANSLATE_NOOP("Commands", "&Previous Conflict"),
                            QT_TRANSLATE_NOOP("Commands", "Positions at previous conflict."), menus::search, 101,
                            "folder-previous", "Ctrl+P"));
    return commands;
}

const CommandTableRegistrar registrar(folderSyncCommands());

} // namespace

} // namespace chrono_compare
