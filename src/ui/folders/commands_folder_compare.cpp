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
#include "folders/folder_display_filters.h"
#include "frame/command_registry.h"

// --- Version ------------------------------------------------------------
// commands_folder_compare.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Shared with the other folder sessions
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

namespace ids = folder_command_ids;

constexpr const char* browseMenu = QT_TRANSLATE_NOOP("Commands", "&Browse for Folder");
constexpr const char* upMenu = QT_TRANSLATE_NOOP("Commands", "&Up One Level");
constexpr const char* synchronizeMenu = QT_TRANSLATE_NOOP("Commands", "S&ynchronize");
constexpr const char* newerMenu = QT_TRANSLATE_NOOP("Commands", "Select &Newer");
constexpr const char* orphansMenu = QT_TRANSLATE_NOOP("Commands", "Select &Orphans");
constexpr const char* columnsMenu = QT_TRANSLATE_NOOP("Commands", "&Columns");
constexpr const char* leftSide = QT_TRANSLATE_NOOP("Commands", "&Left Side");
constexpr const char* rightSide = QT_TRANSLATE_NOOP("Commands", "&Right Side");
constexpr const char* bothSides = QT_TRANSLATE_NOOP("Commands", "&Both Sides");

// The commands of a table, each with what it has next to its texts.
class Table
{
public:
    Command& add(const QString& id, const char* caption, const char* description, std::vector<const char*> menuPath,
                 int position, const char* icon = "")
    {
        Command command;
        command.id = id;
        command.caption = caption;
        command.description = description;
        command.sessionTypes = {SessionType::FolderCompare};
        command.menuPath = std::move(menuPath);
        command.menuPosition = position;
        command.iconName = QString::fromLatin1(icon);
        m_commands.push_back(std::move(command));
        return m_commands.back();
    }

    std::vector<Command> take() { return std::move(m_commands); }

private:
    std::vector<Command> m_commands;
};

void onToolbar(Command& command, const char* caption, int position)
{
    command.toolbarCaption = caption;
    command.toolbarPosition = position;
    command.onToolbar = true;
}

void addSessionMenu(Table& table)
{
    onToolbar(table.add(ids::swap, QT_TRANSLATE_NOOP("Commands", "S&wap Sides"),
                        QT_TRANSLATE_NOOP("Commands", "Exchanges the left and right base folders."), {menus::session},
                        400, "folder-swap"),
              QT_TRANSLATE_NOOP("Commands", "Swap"), 700);
    table.add(ids::back, QT_TRANSLATE_NOOP("Commands", "Bac&k"),
              QT_TRANSLATE_NOOP("Commands", "Goes back to (earlier) compared base folders."), {menus::session}, 410,
              "folder-back")
        .shortcuts = {QStringLiteral("Alt+Left")};
    table.add(ids::forward, QT_TRANSLATE_NOOP("Commands", "&Forward"),
              QT_TRANSLATE_NOOP("Commands", "Goes forward to (later) compared base folders."), {menus::session}, 420,
              "folder-forward")
        .shortcuts = {QStringLiteral("Alt+Right")};
    const char* browse = QT_TRANSLATE_NOOP("Commands", "Browses for an existing folder on the specified side.");
    table.add(ids::browseLeft, leftSide, browse, {menus::session, browseMenu}, 430, "folder-browse");
    table.add(ids::browseRight, rightSide, browse, {menus::session, browseMenu}, 431, "folder-browse");
    const char* up = QT_TRANSLATE_NOOP("Commands", "Changes either or both base folders to their parent folders.");
    table.add(ids::upLeft, leftSide, up, {menus::session, upMenu}, 440, "folder-up");
    table.add(ids::upRight, rightSide, up, {menus::session, upMenu}, 441, "folder-up");
    table.add(ids::upBoth, bothSides, up, {menus::session, upMenu}, 442, "folder-up-both");
    table.add(ids::report, QT_TRANSLATE_NOOP("Commands", "Folder Compare &Report..."),
              QT_TRANSLATE_NOOP("Commands", "Produces a Folder Compare report."), {menus::session}, 500,
              "folder-report");
    table.add(ids::info, QT_TRANSLATE_NOOP("Commands", "Folder Compare &Info"),
              QT_TRANSLATE_NOOP("Commands", "Displays comparison statistics."), {menus::session}, 510, "folder-info")
        .shortcuts = {QStringLiteral("Ctrl+I")};
    table.add(ids::mergeBaseFolders, QT_TRANSLATE_NOOP("Commands", "&Merge Base Folders"),
              QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Merge session based on the current base folders."),
              {menus::session}, 600, "session-folder-merge");
    table.add(ids::syncBaseFolders, QT_TRANSLATE_NOOP("Commands", "S&ync Base Folders"),
              QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Sync session based on the current base folders."),
              {menus::session}, 610, "session-folder-sync");
    table.add(ids::compareParentFolders, QT_TRANSLATE_NOOP("Commands", "Compare &Parent Folders"),
              QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Compare session based on the parent folders of the "
                                            "current base folders."),
              {menus::session}, 620);
}

void addOpenCommands(Table& table)
{
    table.add(ids::open, QT_TRANSLATE_NOOP("Commands", "&Open"),
              QT_TRANSLATE_NOOP("Commands", "Opens the selected items, or opens or closes the selected folder."),
              {menus::actions}, 100);
    table.add(ids::openSubfolders, QT_TRANSLATE_NOOP("Commands", "Open Su&bfolders"),
              QT_TRANSLATE_NOOP("Commands", "Opens the selected folders and all their subfolders."), {menus::actions},
              110);
    table.add(ids::closeSubfolders, QT_TRANSLATE_NOOP("Commands", "Close Subfolders"),
              QT_TRANSLATE_NOOP("Commands", "Closes the selected folders and all their subfolders."),
              {menus::actions}, 120);
    table.add(ids::setAsBase, QT_TRANSLATE_NOOP("Commands", "Set as &Base Folder"),
              QT_TRANSLATE_NOOP("Commands", "Sets the selected folder as the base folder on its side of the "
                                            "comparison, or two selected folders on both sides."),
              {menus::actions}, 130);
    table.add(ids::setAsBaseOnOtherSide, QT_TRANSLATE_NOOP("Commands", "Set as Base on Other Side"),
              QT_TRANSLATE_NOOP("Commands", "Sets the selected folder as the base folder on the other side of the "
                                            "comparison."),
              {menus::actions}, 140);
    table.add(ids::openInNewView, QT_TRANSLATE_NOOP("Commands", "Open in New &View"),
              QT_TRANSLATE_NOOP("Commands", "Opens the selected folders in a new comparison view."), {menus::actions},
              150);
    table.add(ids::openWith, QT_TRANSLATE_NOOP("Commands", "Open Wit&h"),
              QT_TRANSLATE_NOOP("Commands", "Opens the selected items in a view of a chosen type, or in another "
                                            "application."),
              {menus::actions}, 160)
        .kind = CommandKind::Submenu;
    table.add(ids::quickCompare, QT_TRANSLATE_NOOP("Commands", "&Quick Compare"),
              QT_TRANSLATE_NOOP("Commands", "Displays the Quick Compare dialog for the selected files."),
              {menus::actions}, 170);
    table.add(ids::compareTo, QT_TRANSLATE_NOOP("Commands", "Compare &To..."),
              QT_TRANSLATE_NOOP("Commands", "Allows you to select one item, and then click on a second item to compare "
                                            "them in a new view."),
              {menus::actions}, 180)
        .shortcuts = {QStringLiteral("F7")};
    table.add(ids::alignWith, QT_TRANSLATE_NOOP("Commands", "Align &With..."),
              QT_TRANSLATE_NOOP("Commands", "Allows you to select one item, and then click on a second item to force "
                                            "them to be side-by-side."),
              {menus::actions}, 190)
        .shortcuts = {QStringLiteral("F6")};
}

void addCopyCommands(Table& table)
{
    const auto hidden = [](Command& command) { command.inMenu = false; };
    table.add(ids::compareContents, QT_TRANSLATE_NOOP("Commands", "&Compare Contents..."),
              QT_TRANSLATE_NOOP("Commands", "Compares contents of the selected items using one of three methods."),
              {menus::actions}, 200, "folder-compare-contents");
    Command& right = table.add(ids::copyToRight, QT_TRANSLATE_NOOP("Commands", "Copy to Right..."),
                               QT_TRANSLATE_NOOP("Commands", "Copies selected files, folders to the right side."),
                               {menus::actions}, 202, "folder-copy-right");
    right.shortcuts = {QStringLiteral("Ctrl+R")};
    hidden(right);
    Command& left = table.add(ids::copyToLeft, QT_TRANSLATE_NOOP("Commands", "Copy to Left..."),
                              QT_TRANSLATE_NOOP("Commands", "Copies selected files, folders to the left side."),
                              {menus::actions}, 203, "folder-copy-left");
    left.shortcuts = {QStringLiteral("Ctrl+L")};
    hidden(left);
    hidden(table.add(ids::copyToSide, QT_TRANSLATE_NOOP("Commands", "Copy to Side..."),
                     QT_TRANSLATE_NOOP("Commands", "Prompts which side to copy selected files, folders to."),
                     {menus::actions}, 204, "folder-copy-both"));
    onToolbar(table.add(ids::copyToOtherSide, QT_TRANSLATE_NOOP("Commands", "Cop&y to Other Side..."),
                        QT_TRANSLATE_NOOP("Commands", "Copies selected files, folders to the opposite side."),
                        {menus::actions}, 205, "folder-copy-both"),
              QT_TRANSLATE_NOOP("Commands", "Copy"), 500);
    hidden(table.add(ids::moveToRight, QT_TRANSLATE_NOOP("Commands", "Move to Right..."),
                     QT_TRANSLATE_NOOP("Commands", "Moves selected files, folders to the right side."),
                     {menus::actions}, 206, "folder-move-right"));
    hidden(table.add(ids::moveToLeft, QT_TRANSLATE_NOOP("Commands", "Move to Left..."),
                     QT_TRANSLATE_NOOP("Commands", "Moves selected files, folders to the left side."),
                     {menus::actions}, 207, "folder-move-left"));
    hidden(table.add(ids::moveToSide, QT_TRANSLATE_NOOP("Commands", "Move to Side..."),
                     QT_TRANSLATE_NOOP("Commands", "Prompts which side to move selected files, folders to."),
                     {menus::actions}, 208, "folder-move-both"));
    table.add(ids::moveToOtherSide, QT_TRANSLATE_NOOP("Commands", "&Move to Other Side..."),
              QT_TRANSLATE_NOOP("Commands", "Moves selected files, folders to the opposite side."), {menus::actions},
              209, "folder-move-both");
    hidden(table.add(ids::exchange, QT_TRANSLATE_NOOP("Commands", "Exchange..."),
                     QT_TRANSLATE_NOOP("Commands", "Moves selected files, folders on both sides to the opposite side."),
                     {menus::actions}, 210, "folder-exchange"));
    table.add(ids::copyToFolder, QT_TRANSLATE_NOOP("Commands", "Copy to &Folder..."),
              QT_TRANSLATE_NOOP("Commands", "Copies selected files, folders to another folder."), {menus::actions},
              211, "folder-copy-to");
    table.add(ids::moveToFolder, QT_TRANSLATE_NOOP("Commands", "Move to Folder..."),
              QT_TRANSLATE_NOOP("Commands", "Moves selected files, folders to another folder."), {menus::actions}, 212,
              "folder-move-to");
}

void addItemCommands(Table& table)
{
    table.add(ids::deleteItems, QT_TRANSLATE_NOOP("Commands", "&Delete..."),
              QT_TRANSLATE_NOOP("Commands", "Deletes selected files, folders."), {menus::actions}, 220,
              "folder-delete");
    table.add(ids::rename, QT_TRANSLATE_NOOP("Commands", "&Rename..."),
              QT_TRANSLATE_NOOP("Commands", "Renames selected files, folders."), {menus::actions}, 221,
              "folder-rename")
        .shortcuts = {QStringLiteral("F2")};
    table.add(ids::attributes, QT_TRANSLATE_NOOP("Commands", "&Attributes..."),
              QT_TRANSLATE_NOOP("Commands", "Changes file attributes on selected files, folders."), {menus::actions},
              222);
    table.add(ids::touch, QT_TRANSLATE_NOOP("Commands", "To&uch..."),
              QT_TRANSLATE_NOOP("Commands", "Changes timestamps on selected files, folders."), {menus::actions}, 223,
              "folder-touch");
    table.add(ids::exclude, QT_TRANSLATE_NOOP("Commands", "E&xclude..."),
              QT_TRANSLATE_NOOP("Commands", "Excludes selected file, or type of file, from the current session."),
              {menus::actions}, 224);
    table.add(ids::newFolder, QT_TRANSLATE_NOOP("Commands", "&New Folder..."),
              QT_TRANSLATE_NOOP("Commands", "Creates a new folder."), {menus::actions}, 225, "folder-new")
        .shortcuts = {QStringLiteral("Ins")};
    table.add(ids::copyFilename, QT_TRANSLATE_NOOP("Commands", "Copy Filename"),
              QT_TRANSLATE_NOOP("Commands", "Copies a list of the selected items' paths to the clipboard."),
              {menus::actions}, 226);
    table.add(ids::ignored, QT_TRANSLATE_NOOP("Commands", "&Ignored"),
              QT_TRANSLATE_NOOP("Commands", "Suppresses differences in selected items."), {menus::actions}, 227,
              "folder-ignored")
        .kind = CommandKind::Toggle;
    table.add(ids::refreshSelection, QT_TRANSLATE_NOOP("Commands", "Refresh Selection"),
              QT_TRANSLATE_NOOP("Commands", "Refreshes the selected items."), {menus::actions}, 228)
        .shortcuts = {QStringLiteral("Shift+F5")};
    table.add(ids::fileReport, QT_TRANSLATE_NOOP("Commands", "File Compare Report..."),
              QT_TRANSLATE_NOOP("Commands", "Produces a File Compare report for the selected files."),
              {menus::actions}, 229, "folder-report");
    const std::vector<const char*> synchronize{menus::actions, synchronizeMenu};
    table.add(ids::updateRight, QT_TRANSLATE_NOOP("Commands", "Update &Right..."),
              QT_TRANSLATE_NOOP("Commands", "Copies newer and orphan items from left to right."), synchronize, 300,
              "folder-update-right");
    table.add(ids::updateLeft, QT_TRANSLATE_NOOP("Commands", "Update &Left..."),
              QT_TRANSLATE_NOOP("Commands", "Copies newer and orphan items from right to left."), synchronize, 301,
              "folder-update-left");
    table.add(ids::updateBoth, QT_TRANSLATE_NOOP("Commands", "Update &Both..."),
              QT_TRANSLATE_NOOP("Commands", "Performs a bidirectional update by copying newer and orphan items from "
                                            "left to right and from right to left."),
              synchronize, 302, "folder-update-both");
    table.add(ids::mirrorToRight, QT_TRANSLATE_NOOP("Commands", "&Mirror to Right..."),
              QT_TRANSLATE_NOOP("Commands", "Replaces all different items on right, deletes any right-side orphans, "
                                            "and copies any left-side orphans to the right."),
              synchronize, 303, "folder-mirror-right")
        .shortcuts = {QStringLiteral("Ctrl+Shift+R")};
    table.add(ids::mirrorToLeft, QT_TRANSLATE_NOOP("Commands", "M&irror to Left..."),
              QT_TRANSLATE_NOOP("Commands", "Replaces all different items on left, deletes any left-side orphans, and "
                                            "copies any right-side orphans to the left."),
              synchronize, 304, "folder-mirror-left")
        .shortcuts = {QStringLiteral("Ctrl+Shift+L")};
}

void addEditMenu(Table& table)
{
    onToolbar(table.add(ids::expandAll, QT_TRANSLATE_NOOP("Commands", "&Expand All"),
                        QT_TRANSLATE_NOOP("Commands", "Opens all folders in view."), {menus::edit}, 100,
                        "folder-expand-all"),
              QT_TRANSLATE_NOOP("Commands", "Expand"), 600);
    onToolbar(table.add(ids::collapseAll, QT_TRANSLATE_NOOP("Commands", "&Collapse All"),
                        QT_TRANSLATE_NOOP("Commands", "Closes all folders in view."), {menus::edit}, 101,
                        "folder-collapse-all"),
              QT_TRANSLATE_NOOP("Commands", "Collapse"), 610);
    Command& all = table.add(ids::selectAll, QT_TRANSLATE_NOOP("Commands", "Select &All"),
                             QT_TRANSLATE_NOOP("Commands", "Selects all visible items."), {menus::edit}, 102,
                             "folder-select-all");
    all.shortcuts = {QStringLiteral("Ctrl+A")};
    onToolbar(all, QT_TRANSLATE_NOOP("Commands", "Select"), 620);
    Command& files = table.add(ids::selectAllFiles, QT_TRANSLATE_NOOP("Commands", "Select All &Files"),
                               QT_TRANSLATE_NOOP("Commands", "Selects all visible files."), {menus::edit}, 103,
                               "folder-select-files");
    files.shortcuts = {QStringLiteral("Ctrl+Shift+A")};
    onToolbar(files, QT_TRANSLATE_NOOP("Commands", "Files"), 630);
    const char* newer =
        QT_TRANSLATE_NOOP("Commands", "Selects all visible files that are newer on the specified side.");
    table.add(ids::selectNewerLeft, leftSide, newer, {menus::edit, newerMenu}, 104);
    table.add(ids::selectNewerRight, rightSide, newer, {menus::edit, newerMenu}, 105);
    table.add(ids::selectNewerBoth, bothSides, newer, {menus::edit, newerMenu}, 106);
    const char* orphans = QT_TRANSLATE_NOOP("Commands", "Selects all visible orphan files on the specified side.");
    table.add(ids::selectOrphansLeft, leftSide, orphans, {menus::edit, orphansMenu}, 107);
    table.add(ids::selectOrphansRight, rightSide, orphans, {menus::edit, orphansMenu}, 108);
    table.add(ids::selectOrphansBoth, bothSides, orphans, {menus::edit, orphansMenu}, 109);
    table.add(ids::invertSelection, QT_TRANSLATE_NOOP("Commands", "&Invert Selection"),
              QT_TRANSLATE_NOOP("Commands", "Selects all items not currently selected, and deselects all items "
                                            "currently selected."),
              {menus::edit}, 110);
    Command& refresh = table.add(ids::refresh, QT_TRANSLATE_NOOP("Commands", "&Refresh"),
                                 QT_TRANSLATE_NOOP("Commands", "Refreshes open folders."), {menus::edit}, 111,
                                 "folder-refresh");
    refresh.shortcuts = {QStringLiteral("F5")};
    onToolbar(refresh, QT_TRANSLATE_NOOP("Commands", "Refresh"), 640);
    table.add(ids::fullRefresh, QT_TRANSLATE_NOOP("Commands", "F&ull Refresh"),
              QT_TRANSLATE_NOOP("Commands", "Refreshes entire comparison."), {menus::edit}, 112, "folder-refresh")
        .shortcuts = {QStringLiteral("Ctrl+F5")};
    Command& stop = table.add(ids::stop, QT_TRANSLATE_NOOP("Commands", "Stop"),
                              QT_TRANSLATE_NOOP("Commands", "Stops scanning folders and comparing files."),
                              {menus::edit}, 113, "folder-stop");
    stop.inMenu = false;
    onToolbar(stop, QT_TRANSLATE_NOOP("Commands", "Stop"), 710);
}

void addSearchMenu(Table& table)
{
    table.add(ids::nextDifference, QT_TRANSLATE_NOOP("Commands", "&Next Difference"),
              QT_TRANSLATE_NOOP("Commands", "Positions at next difference."), {menus::search}, 100, "folder-next")
        .shortcuts = {QStringLiteral("Ctrl+N")};
    table.add(ids::previousDifference, QT_TRANSLATE_NOOP("Commands", "&Previous Difference"),
              QT_TRANSLATE_NOOP("Commands", "Positions at previous difference."), {menus::search}, 101,
              "folder-previous")
        .shortcuts = {QStringLiteral("Ctrl+P")};
    table.add(ids::findFilename, QT_TRANSLATE_NOOP("Commands", "&Find Filename..."),
              QT_TRANSLATE_NOOP("Commands", "Finds filename matching search string."), {menus::search}, 102,
              "command-search")
        .shortcuts = {QStringLiteral("Ctrl+F")};
    table.add(ids::findNextFilename, QT_TRANSLATE_NOOP("Commands", "Find N&ext Filename"),
              QT_TRANSLATE_NOOP("Commands", "Finds next filename matching search string."), {menus::search}, 103)
        .shortcuts = {QStringLiteral("F3")};
    table.add(ids::findPreviousFilename, QT_TRANSLATE_NOOP("Commands", "Find Pre&vious Filename"),
              QT_TRANSLATE_NOOP("Commands", "Finds previous filename matching search string."), {menus::search}, 104)
        .shortcuts = {QStringLiteral("Shift+F3")};
}

void addDisplayFilters(Table& table)
{
    int index = 0;
    for (const FolderDisplayFilter& filter : folderDisplayFilters()) {
        Command& command = table.add(filter.commandId(), filter.caption, filter.description, {menus::view},
                                     100 + index, filter.icon);
        command.kind = CommandKind::Toggle;
        command.inMenu = filter.filter != folders::DisplayFilter::None;
        command.toolbarCaption = filter.toolbarCaption;
        command.toolbarPosition = filter.toolbarPosition;
        command.displayFilterModes = filter.modes;
        ++index;
    }
    Command& differences = table.add(ids::differences, QT_TRANSLATE_NOOP("Commands", "Show Differences"),
                                     QT_TRANSLATE_NOOP("Commands", "Shows the differences, or another combination."),
                                     {}, 0, "filter-differences");
    differences.kind = CommandKind::ToggleWithMenu;
    differences.toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Diffs");
    differences.toolbarPosition = 110;
    differences.displayFilterModes = {DisplayFilterMode::DropDown};
    index = 0;
    for (const FolderStatusToggle& toggle : folderStatusToggles()) {
        Command& command = table.add(toggle.commandId(), toggle.caption,
                                     QT_TRANSLATE_NOOP("Commands", "Shows or hides the items with this result."), {},
                                     0, toggle.icon);
        command.kind = CommandKind::Toggle;
        command.toolbarPosition = 150 + index;
        command.displayFilterModes = {DisplayFilterMode::Toggles};
        ++index;
    }
}

void addViewMenu(Table& table)
{
    addDisplayFilters(table);
    int index = 0;
    for (const FolderStructureChoice& choice : folderStructureChoices()) {
        table.add(choice.commandId(), choice.caption, choice.description, {menus::view}, 200 + index, choice.icon)
            .kind = CommandKind::Toggle;
        ++index;
    }
    Command& structure = table.add(ids::structureMenu, QT_TRANSLATE_NOOP("Commands", "Structure"),
                                   QT_TRANSLATE_NOOP("Commands", "Chooses which folders are shown."), {}, 0,
                                   "structure-compare");
    structure.kind = CommandKind::ToggleWithMenu;
    onToolbar(structure, QT_TRANSLATE_NOOP("Commands", "Structure"), 200);
    Command& minor = table.add(ids::ignoreUnimportant, QT_TRANSLATE_NOOP("Commands", "Ignore &Unimportant Differences"),
                               QT_TRANSLATE_NOOP("Commands", "Treats unimportant differences as same."), {menus::view},
                               300, "folder-minor");
    minor.kind = CommandKind::Toggle;
    onToolbar(minor, QT_TRANSLATE_NOOP("Commands", "Minor"), 300);
    Command& peek = table.add(ids::suppressFilters, QT_TRANSLATE_NOOP("Commands", "Suppress &Filters"),
                              QT_TRANSLATE_NOOP("Commands", "Temporarily suppresses file filters and display filters."),
                              {menus::view}, 310, "folder-peek");
    peek.kind = CommandKind::Toggle;
    onToolbar(peek, QT_TRANSLATE_NOOP("Commands", "Peek"), 820);
    Command& edit = table.add(ids::filterEdit, QT_TRANSLATE_NOOP("Commands", "Filters Edit"), "", {}, 0);
    edit.kind = CommandKind::ToolbarWidget;
    onToolbar(edit, QT_TRANSLATE_NOOP("Commands", "Filters Edit"), 800);
    onToolbar(table.add(ids::filters, QT_TRANSLATE_NOOP("Commands", "File Filters..."),
                        QT_TRANSLATE_NOOP("Commands", "Opens the Name Filters of the session settings."), {}, 0,
                        "folder-filters"),
              QT_TRANSLATE_NOOP("Commands", "Filters"), 810);
    const std::vector<const char*> columns{menus::view, columnsMenu};
    const char* columnText = QT_TRANSLATE_NOOP("Commands", "Shows or hides view columns.");
    const std::pair<folders::Column, const char*> captions[] = {
        {folders::Column::Extension, QT_TRANSLATE_NOOP("Commands", "&Ext")},
        {folders::Column::Size, QT_TRANSLATE_NOOP("Commands", "&Size")},
        {folders::Column::Crc, QT_TRANSLATE_NOOP("Commands", "&CRC")},
        {folders::Column::Modified, QT_TRANSLATE_NOOP("Commands", "&Modified")},
        {folders::Column::Attributes, QT_TRANSLATE_NOOP("Commands", "&Attributes")},
        {folders::Column::Owner, QT_TRANSLATE_NOOP("Commands", "&Owner")},
        {folders::Column::Group, QT_TRANSLATE_NOOP("Commands", "&Group")},
    };
    index = 0;
    for (const auto& [column, caption] : captions) {
        table.add(ids::column.arg(static_cast<int>(column)), caption, columnText, columns, 900 + index).kind =
            CommandKind::Toggle;
        ++index;
    }
    table.add(ids::legend, QT_TRANSLATE_NOOP("Commands", "&Legend"),
              QT_TRANSLATE_NOOP("Commands", "Displays a window that lists what the different folder colors mean."),
              {menus::view}, 910)
        .shortcuts = {QStringLiteral("Ctrl+Alt+L")};
    table.add(ids::log, QT_TRANSLATE_NOOP("Commands", "Lo&g"),
              QT_TRANSLATE_NOOP("Commands", "Shows or hides the log panel."), {menus::view}, 980)
        .kind = CommandKind::Toggle;
}

} // namespace

std::vector<Command> folderCompareCommands()
{
    Table table;
    addSessionMenu(table);
    addOpenCommands(table);
    addCopyCommands(table);
    addItemCommands(table);
    addEditMenu(table);
    addSearchMenu(table);
    addViewMenu(table);
    return table.take();
}

namespace {

const CommandTableRegistrar registrar(folderCompareCommands());

} // namespace

} // namespace chrono_compare
