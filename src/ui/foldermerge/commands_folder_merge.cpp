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
#include "foldermerge/merge_command_ids.h"
#include "foldermerge/merge_filters.h"
#include "frame/command_registry.h"

#include <QHash>

// --- Version ------------------------------------------------------------
// commands_folder_merge.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

namespace {

namespace ids = folder_command_ids;
namespace own = merge_command_ids;

constexpr const char* browseMenu = QT_TRANSLATE_NOOP("Commands", "&Browse for Folder");
constexpr const char* upMenu = QT_TRANSLATE_NOOP("Commands", "&Up One Level");
constexpr const char* compareMenu = QT_TRANSLATE_NOOP("Commands", "&Compare to Output");
constexpr const char* leftSide = QT_TRANSLATE_NOOP("Commands", "&Left Side");
constexpr const char* centerSide = QT_TRANSLATE_NOOP("Commands", "&Center Side");
constexpr const char* rightSide = QT_TRANSLATE_NOOP("Commands", "&Right Side");
constexpr const char* outputSide = QT_TRANSLATE_NOOP("Commands", "&Output Side");
constexpr const char* allSides = QT_TRANSLATE_NOOP("Commands", "&All Sides");

// Where the commands taken from Folder Compare stand in the menu; -1: where they stand there.
QHash<QString, int> places()
{
    return {{ids::swap, -1},           {ids::back, -1},          {ids::forward, -1},
            {ids::browseLeft, 430},    {ids::browseRight, 433},  {ids::upLeft, 440},
            {ids::upRight, 443},       {ids::upBoth, 445},       {ids::info, 500},
            {ids::open, -1},           {ids::openSubfolders, -1}, {ids::closeSubfolders, -1},
            {ids::setAsBase, -1},      {ids::openInNewView, -1}, {ids::openWith, -1},
            {ids::quickCompare, -1},   {ids::compareTo, -1},     {ids::compareContents, 200},
            {ids::exclude, -1},        {ids::copyFilename, -1},  {ids::ignored, -1},
            {ids::refreshSelection, -1}, {ids::expandAll, -1},   {ids::collapseAll, -1},
            {ids::selectAll, -1},      {ids::selectAllFiles, -1}, {ids::invertSelection, -1},
            {ids::refresh, -1},        {ids::fullRefresh, -1},   {ids::stop, -1},
            {ids::nextDifference, -1}, {ids::previousDifference, -1}, {ids::findFilename, -1},
            {ids::findNextFilename, -1}, {ids::findPreviousFilename, -1}, {ids::structureMenu, -1},
            {ids::ignoreUnimportant, -1}, {ids::suppressFilters, 320}, {ids::filterEdit, -1},
            {ids::filters, -1},        {ids::legend, -1},        {ids::log, -1}};
}

Command made(const QString& id, const char* caption, const char* description, std::vector<const char*> menu,
             int position, const char* icon = "")
{
    Command command;
    command.id = id;
    command.caption = caption;
    command.description = description;
    command.sessionTypes = {SessionType::FolderMerge};
    command.menuPath = std::move(menu);
    command.menuPosition = position;
    command.iconName = QString::fromLatin1(icon);
    return command;
}

void addSessionCommands(std::vector<Command>& commands)
{
    const char* browse = QT_TRANSLATE_NOOP("Commands", "Browses for an existing folder on the specified side.");
    const char* up = QT_TRANSLATE_NOOP("Commands", "Changes specified base folders to their parent folders.");
    const char* compare = QT_TRANSLATE_NOOP("Commands", "Opens the base folder on the indicated side and the output "
                                                        "base folder in a new Folder Compare session.");
    commands.push_back(made(own::browseCenter, centerSide, browse, {menus::session, browseMenu}, 432, "folder-browse"));
    commands.push_back(made(own::browseOutput, outputSide, browse, {menus::session, browseMenu}, 434, "folder-browse"));
    commands.push_back(made(own::upCenter, centerSide, up, {menus::session, upMenu}, 442, "folder-up"));
    commands.push_back(made(own::upOutput, outputSide, up, {menus::session, upMenu}, 444, "folder-up"));
    commands.push_back(made(own::compareLeft, leftSide, compare, {menus::session, compareMenu}, 600));
    commands.push_back(made(own::compareCenter, centerSide, compare, {menus::session, compareMenu}, 601));
    commands.push_back(made(own::compareRight, rightSide, compare, {menus::session, compareMenu}, 602));
    commands.push_back(made(own::mergeParents, QT_TRANSLATE_NOOP("Commands", "Merge &Parent Folders"),
                            QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Merge session based on the parent "
                                                          "folders of the current base folders."),
                            {menus::session}, 610));
}

void addFilters(std::vector<Command>& commands)
{
    int place = 0;
    for (const MergeFilterChoice& choice : mergeFilterChoices()) {
        Command command = made(choice.commandId(), choice.caption, choice.description, {menus::view}, 100 + place++,
                               choice.icon);
        command.kind = CommandKind::Toggle;
        command.inMenu = choice.filter != folders::MergeDisplayFilter::None;
        if (choice.filter == folders::MergeDisplayFilter::All) {
            command.toolbarCaption = QT_TRANSLATE_NOOP("Commands", "All");
            command.toolbarPosition = 100;
            command.onToolbar = true;
        } else if (choice.filter == folders::MergeDisplayFilter::Unchanged) {
            command.toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Same");
            command.toolbarPosition = 120;
            command.onToolbar = true;
        }
        commands.push_back(command);
    }
    Command changes = made(own::changes, QT_TRANSLATE_NOOP("Commands", "Show Changes"),
                           QT_TRANSLATE_NOOP("Commands", "Shows the changes, or some of them."), {}, 0,
                           "filter-differences");
    changes.kind = CommandKind::ToggleWithMenu;
    changes.toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Diffs");
    changes.toolbarPosition = 110;
    changes.onToolbar = true;
    commands.push_back(changes);
}

std::vector<Command> folderMergeCommands()
{
    std::vector<Command> commands;
    const QHash<QString, int> taken = places();
    const QString columnStart = ids::column.left(ids::column.size() - 2);
    const QString structureStart = ids::structure.left(ids::structure.size() - 2);
    for (Command command : folderCompareCommands()) {
        const auto place = taken.constFind(command.id);
        if (place == taken.constEnd() && !command.id.startsWith(columnStart)
            && !command.id.startsWith(structureStart)) {
            continue;
        }
        command.sessionTypes = {SessionType::FolderMerge};
        if (place != taken.constEnd() && *place >= 0) {
            command.menuPosition = *place;
        }
        if (command.id == ids::upBoth) {
            command.caption = allSides;
        } else if (command.id == ids::info) {
            command.caption = QT_TRANSLATE_NOOP("Commands", "Folder Merge &Info");
        }
        commands.push_back(command);
    }
    addSessionCommands(commands);
    addFilters(commands);
    commands.push_back(made(own::merge, QT_TRANSLATE_NOOP("Commands", "&Merge..."),
                            QT_TRANSLATE_NOOP("Commands", "Performs automated merge of selected items."),
                            {menus::actions}, 205, "merge-run"));
    commands.back().toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Merge");
    commands.back().toolbarPosition = 500;
    commands.back().onToolbar = true;
    commands.push_back(made(own::copyToOutput, QT_TRANSLATE_NOOP("Commands", "Copy to &Output..."),
                            QT_TRANSLATE_NOOP("Commands", "Copies selected files, folders to the output folder."),
                            {menus::actions}, 206, "merge-to-output"));
    commands.back().toolbarCaption = QT_TRANSLATE_NOOP("Commands", "To Output");
    commands.back().toolbarPosition = 510;
    commands.back().onToolbar = true;
    commands.push_back(made(own::ignoreSameChanges, QT_TRANSLATE_NOOP("Commands", "Ignore &Same Changes"),
                            QT_TRANSLATE_NOOP("Commands", "Treats same changes as same."), {menus::view}, 310));
    commands.back().kind = CommandKind::Toggle;
    commands.push_back(made(own::centerPane, QT_TRANSLATE_NOOP("Commands", "Center &Pane"),
                            QT_TRANSLATE_NOOP("Commands", "Shows or hides the center pane."), {menus::view}, 899));
    commands.back().kind = CommandKind::Toggle;
    commands.back().menuPosition = 900;
    return commands;
}

const CommandTableRegistrar registrar(folderMergeCommands());

} // namespace

} // namespace chrono_compare
