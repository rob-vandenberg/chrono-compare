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
#include "tablecompare/table_command_ids.h"
#include "textcompare/text_command_tables.h"

// --- Version ------------------------------------------------------------
// commands_table_compare.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

namespace ids = table_command_ids;
namespace text = text_command_ids;

struct Item
{
    QString id;
    const char* caption;
    const char* description;
    const char* menu;
    int position;
    QString shortcut{};
    const char* icon = "";
    bool hidden = false;
    CommandKind kind = CommandKind::Action;
};

Command commandOf(const Item& item)
{
    Command command;
    command.id = item.id;
    command.caption = item.caption;
    command.description = item.description;
    command.sessionTypes = {SessionType::TableCompare};
    command.kind = item.kind;
    command.menuPath = {item.menu};
    command.menuPosition = item.position;
    command.inMenu = !item.hidden;
    command.iconName = QString::fromLatin1(item.icon);
    if (!item.shortcut.isEmpty()) {
        command.shortcuts = {item.shortcut};
    }
    return command;
}

std::vector<Command> commandsOf(const std::vector<Item>& items)
{
    std::vector<Command> commands;
    for (const Item& item : items) {
        commands.push_back(commandOf(item));
    }
    return commands;
}

// The same as in Text Compare.
std::vector<Command> sharedCommands()
{
    std::vector<Command> commands = textCommandsFor(
        SessionType::TableCompare,
        {text::swapSides,        text::reload,       text::recompare,     text::report,        text::info,
         text::compareUsing,     text::compareParents, text::openFile,    text::openClipboard, text::openWith,
         text::saveFile,         text::saveFileAs,   text::undo,          text::redo,          text::alignWith,
         text::copyToSide,       text::copyToLeft,   text::copyToRight,   text::cut,           text::copy,
         text::paste,            text::deleteSelection, text::selectAll,  text::nextFiles,     text::previousFiles,
         text::copyRightAndNext, text::copyLeftAndNext, text::nextEdit,   text::previousEdit,  text::find,
         text::replace,          text::findNext,     text::findPrevious,  text::goTo,          text::format,
         text::showAll,          text::showDifferences, text::showSame,   text::showNone,
         text::ignoreUnimportant, text::visibleWhitespace, text::displayFont, text::increaseFont,
         text::decreaseFont,     text::resetFont,    text::sideBySide,    text::overUnder,     text::thumbnail,
         text::textDetails,      text::fileInfo});
    const auto describe = [&commands](const QString& id, const char* caption, const char* description, int position) {
        Command& command = commandIn(commands, id);
        command.caption = caption;
        command.description = description;
        command.menuPosition = position;
    };
    const auto move = [&commands](const QString& id, int position) {
        commandIn(commands, id).menuPosition = position;
    };
    describe(text::report, QT_TRANSLATE_NOOP("Commands", "Table Compare Re&port..."),
             QT_TRANSLATE_NOOP("Commands", "Produces the Table Compare report."), 500);
    describe(text::info, QT_TRANSLATE_NOOP("Commands", "Ta&ble Compare Info"),
             QT_TRANSLATE_NOOP("Commands", "Displays comparison statistics."), 510);
    describe(text::alignWith, QT_TRANSLATE_NOOP("Commands", "Ali&gn With..."),
             QT_TRANSLATE_NOOP("Commands", "Allows you to select a row, and then click on a row on the other side to "
                                           "force them to be side-by-side."),
             200);
    describe(text::copyToSide, QT_TRANSLATE_NOOP("Commands", "Copy to &Right"),
             QT_TRANSLATE_NOOP("Commands", "Copies selected rows to opposite side."), 210);
    describe(text::copyToLeft, QT_TRANSLATE_NOOP("Commands", "Copy to Left"),
             QT_TRANSLATE_NOOP("Commands", "Copies selected rows to the left side."), 212);
    describe(text::copyToRight, QT_TRANSLATE_NOOP("Commands", "Copy to Right"),
             QT_TRANSLATE_NOOP("Commands", "Copies selected rows to the right side."), 214);
    describe(text::selectAll, QT_TRANSLATE_NOOP("Commands", "Select &All"),
             QT_TRANSLATE_NOOP("Commands", "Selects all visible rows in the current pane."), 600);
    describe(text::nextEdit, QT_TRANSLATE_NOOP("Commands", "Next &Edit"),
             QT_TRANSLATE_NOOP("Commands", "Positions at the next edited row beyond the cursor."), 200);
    describe(text::previousEdit, QT_TRANSLATE_NOOP("Commands", "Previous Edi&t"),
             QT_TRANSLATE_NOOP("Commands", "Positions at previous edited row before the cursor."), 210);
    describe(text::goTo, QT_TRANSLATE_NOOP("Commands", "&Go To..."),
             QT_TRANSLATE_NOOP("Commands", "Positions at specified row and column."), 400);
    describe(text::showAll, QT_TRANSLATE_NOOP("Commands", "Show &All"),
             QT_TRANSLATE_NOOP("Commands", "Shows all rows, with or without differences."), 100);
    describe(text::showDifferences, QT_TRANSLATE_NOOP("Commands", "Show &Differences"),
             QT_TRANSLATE_NOOP("Commands", "Shows only rows with differences."), 110);
    describe(text::showSame, QT_TRANSLATE_NOOP("Commands", "Show &Same"),
             QT_TRANSLATE_NOOP("Commands", "Shows only rows without differences."), 120);
    describe(text::showNone, QT_TRANSLATE_NOOP("Commands", "Show None"),
             QT_TRANSLATE_NOOP("Commands", "Hides all rows."), 130);
    move(text::ignoreUnimportant, 200);
    move(text::visibleWhitespace, 400);
    move(text::sideBySide, 500);
    putOnToolbar(commandIn(commands, text::showAll), QT_TRANSLATE_NOOP("Commands", "All"), 200);
    putOnToolbar(commandIn(commands, text::showDifferences), QT_TRANSLATE_NOOP("Commands", "Diffs"), 210);
    putOnToolbar(commandIn(commands, text::showSame), QT_TRANSLATE_NOOP("Commands", "Same"), 220);
    putOnToolbar(commandIn(commands, text::ignoreUnimportant), QT_TRANSLATE_NOOP("Commands", "Minor"), 310);
    putOnToolbar(commandIn(commands, text::format), QT_TRANSLATE_NOOP("Commands", "Format"), 410);
    putOnToolbar(commandIn(commands, text::copyToSide), QT_TRANSLATE_NOOP("Commands", "Copy"), 500);
    putOnToolbar(commandIn(commands, text::undo), QT_TRANSLATE_NOOP("Commands", "Undo"), 520, false);
    putOnToolbar(commandIn(commands, text::redo), QT_TRANSLATE_NOOP("Commands", "Redo"), 530, false);
    putOnToolbar(commandIn(commands, text::swapSides), QT_TRANSLATE_NOOP("Commands", "Swap"), 700);
    putOnToolbar(commandIn(commands, text::reload), QT_TRANSLATE_NOOP("Commands", "Reload"), 710);
    putOnToolbar(commandIn(commands, text::saveFile), QT_TRANSLATE_NOOP("Commands", "Save"), 720, false);
    return commands;
}

std::vector<Command> fileCommands()
{
    return commandsOf({
        {ids::openOnFileSystem, QT_TRANSLATE_NOOP("Commands", "Open File on File System..."),
         QT_TRANSLATE_NOOP("Commands", "Opens an existing local file into the picked pane."), menus::file, 102, {},
         "command-open-file", true},
        {ids::openUsingProfile, QT_TRANSLATE_NOOP("Commands", "Open File Using Profile..."),
         QT_TRANSLATE_NOOP("Commands", "Opens an existing file into the picked pane using a profile."), menus::file,
         104, {}, "", true},
        {ids::saveOnFileSystemAs, QT_TRANSLATE_NOOP("Commands", "Save File on File System As..."),
         QT_TRANSLATE_NOOP("Commands", "Saves the file from the picked pane with a new name on the file system."),
         menus::file, 142, {}, "", true},
        {ids::saveUsingProfileAs, QT_TRANSLATE_NOOP("Commands", "Save File Using Profile As..."),
         QT_TRANSLATE_NOOP("Commands", "Saves the file from the picked pane with a new name using a profile."),
         menus::file, 144, {}, "", true},
    });
}

std::vector<Command> editCommands()
{
    std::vector<Command> commands = commandsOf({
        {ids::copyCellToSide, QT_TRANSLATE_NOOP("Commands", "Copy Cell to R&ight"),
         QT_TRANSLATE_NOOP("Commands", "Copies selected cells to other side."), menus::edit, 220,
         QStringLiteral("Ctrl+Shift+R"), "command-copy-line-right"},
        {ids::copyCellToLeft, QT_TRANSLATE_NOOP("Commands", "Copy Cell to Left"),
         QT_TRANSLATE_NOOP("Commands", "Copies selected cells to the left side."), menus::edit, 222, {},
         "command-copy-line-left", true},
        {ids::copyCellToRight, QT_TRANSLATE_NOOP("Commands", "Copy Cell to Right"),
         QT_TRANSLATE_NOOP("Commands", "Copies selected cells to the right side."), menus::edit, 224, {},
         "command-copy-line-right", true},
        {ids::deleteRow, QT_TRANSLATE_NOOP("Commands", "Delete Ro&w"),
         QT_TRANSLATE_NOOP("Commands", "Deletes selected rows."), menus::edit, 400},
        {ids::deleteColumn, QT_TRANSLATE_NOOP("Commands", "Delete Col&umn"),
         QT_TRANSLATE_NOOP("Commands", "Deletes selected columns."), menus::edit, 410},
        {ids::insertRowBefore, QT_TRANSLATE_NOOP("Commands", "Insert Row &Before"),
         QT_TRANSLATE_NOOP("Commands", "Inserts new row above current row."), menus::edit, 420},
        {ids::insertRowAfter, QT_TRANSLATE_NOOP("Commands", "Insert Row A&fter"),
         QT_TRANSLATE_NOOP("Commands", "Inserts new row below current row."), menus::edit, 430},
        {ids::insertColumnBefore, QT_TRANSLATE_NOOP("Commands", "Insert Column B&efore"),
         QT_TRANSLATE_NOOP("Commands", "Inserts new column to the left of current column."), menus::edit, 440},
        {ids::insertColumnAfter, QT_TRANSLATE_NOOP("Commands", "Insert Column Af&ter"),
         QT_TRANSLATE_NOOP("Commands", "Inserts new column to the right of current column."), menus::edit, 450},
        {ids::modify, QT_TRANSLATE_NOOP("Commands", "&Modify"),
         QT_TRANSLATE_NOOP("Commands", "Toggles edit mode on current cell."), menus::edit, 500,
         QStringLiteral("F2")},
        {ids::sort, QT_TRANSLATE_NOOP("Commands", "&Sort..."),
         QT_TRANSLATE_NOOP("Commands", "Sorts selected data."), menus::edit, 510},
    });
    putOnToolbar(commandIn(commands, ids::copyCellToSide), QT_TRANSLATE_NOOP("Commands", "Copy Cell"), 505, false);
    return commands;
}

std::vector<Command> searchCommands()
{
    std::vector<Command> commands = commandsOf({
        {ids::nextCell, QT_TRANSLATE_NOOP("Commands", "Next &Difference Cell"),
         QT_TRANSLATE_NOOP("Commands", "Positions at next difference cell."), menus::search, 100,
         QStringLiteral("Ctrl+Shift+N"), "command-next-difference"},
        {ids::previousCell, QT_TRANSLATE_NOOP("Commands", "Previous D&ifference Cell"),
         QT_TRANSLATE_NOOP("Commands", "Positions at previous difference cell."), menus::search, 110,
         QStringLiteral("Ctrl+Shift+P"), "command-previous-difference"},
        {ids::nextRow, QT_TRANSLATE_NOOP("Commands", "&Next Difference Row"),
         QT_TRANSLATE_NOOP("Commands", "Positions at next difference row."), menus::search, 120,
         QStringLiteral("Ctrl+N"), "command-next-section"},
        {ids::previousRow, QT_TRANSLATE_NOOP("Commands", "&Previous Difference Row"),
         QT_TRANSLATE_NOOP("Commands", "Positions at previous difference row."), menus::search, 130,
         QStringLiteral("Ctrl+P"), "command-previous-section"},
        {ids::nextSheet, QT_TRANSLATE_NOOP("Commands", "Next Difference S&heet"),
         QT_TRANSLATE_NOOP("Commands", "Positions at next difference sheet."), menus::search, 134},
        {ids::previousSheet, QT_TRANSLATE_NOOP("Commands", "Previous Difference Sh&eet"),
         QT_TRANSLATE_NOOP("Commands", "Positions at previous difference sheet."), menus::search, 136},
    });
    putOnToolbar(commandIn(commands, ids::nextRow), QT_TRANSLATE_NOOP("Commands", "Next Diff"), 600);
    putOnToolbar(commandIn(commands, ids::previousRow), QT_TRANSLATE_NOOP("Commands", "Prev Diff"), 610);
    return commands;
}

std::vector<Command> viewCommands()
{
    return commandsOf({
        {ids::hideSameColumns, QT_TRANSLATE_NOOP("Commands", "&Hide Same Columns"),
         QT_TRANSLATE_NOOP("Commands", "Hides columns with no differences."), menus::view, 300, {}, "", false,
         CommandKind::Toggle},
        {ids::resizeColumns, QT_TRANSLATE_NOOP("Commands", "Resize &Columns to Fit"),
         QT_TRANSLATE_NOOP("Commands", "Makes columns wide enough for data to be fully visible."), menus::view, 310},
        {ids::rowNumbers, QT_TRANSLATE_NOOP("Commands", "Row &Numbers"),
         QT_TRANSLATE_NOOP("Commands", "Shows or hides row numbers."), menus::view, 410, {}, "", false,
         CommandKind::Toggle},
    });
}

const CommandTableRegistrar sharedRegistrar(sharedCommands());
const CommandTableRegistrar fileRegistrar(fileCommands());
const CommandTableRegistrar editRegistrar(editCommands());
const CommandTableRegistrar searchRegistrar(searchCommands());
const CommandTableRegistrar viewRegistrar(viewCommands());

} // namespace

} // namespace chrono_compare
