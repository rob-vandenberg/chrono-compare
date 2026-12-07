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
#include "textcompare/text_command_tables.h"
#include "textcompare/text_compare_command_ids.h"
#include "textedit/text_edit_command_ids.h"

// --- Version ------------------------------------------------------------
// commands_text_edit.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

namespace {

namespace ids = text_command_ids;

std::vector<Command> textEditCommands()
{
    const QStringList taken = QStringList{ids::openFile,        ids::openWith,       ids::saveFile,
                                          ids::saveFileAs,      ids::undo,           ids::redo,
                                          ids::increaseIndent,  ids::decreaseIndent, ids::cut,
                                          ids::copy,            ids::paste,          ids::deleteSelection,
                                          ids::deleteLine,      ids::deleteToStartOfLine,
                                          ids::deleteToEndOfLine, ids::deleteWord,   ids::deleteToStartOfWord,
                                          ids::deleteToEndOfWord, ids::insertLineBefore,
                                          ids::insertLineAfter, ids::selectAll,      ids::trimTrailing,
                                          ids::spacesToTabs,    ids::tabsToSpaces,   ids::endingsWindows,
                                          ids::endingsUnix,     ids::endingsMac,     ids::nextEdit,
                                          ids::previousEdit,    ids::find,           ids::replace,
                                          ids::findNext,        ids::findPrevious,   ids::goTo,
                                          ids::visibleWhitespace, ids::lineNumbers,  ids::syntaxHighlighting,
                                          ids::wordWrap,        ids::displayFont,    ids::increaseFont,
                                          ids::decreaseFont,    ids::resetFont,      ids::fileInfo}
        + bookmarkCommandIds();
    std::vector<Command> commands = textCommandsFor(SessionType::TextEdit, taken);
    putOnToolbar(commandIn(commands, ids::undo), QT_TRANSLATE_NOOP("Commands", "Undo"), 200);
    putOnToolbar(commandIn(commands, ids::redo), QT_TRANSLATE_NOOP("Commands", "Redo"), 210);
    putOnToolbar(commandIn(commands, ids::cut), QT_TRANSLATE_NOOP("Commands", "Cut"), 220);
    putOnToolbar(commandIn(commands, ids::copy), QT_TRANSLATE_NOOP("Commands", "Copy"), 230);
    putOnToolbar(commandIn(commands, ids::paste), QT_TRANSLATE_NOOP("Commands", "Paste"), 240);
    putOnToolbar(commandIn(commands, ids::deleteSelection), QT_TRANSLATE_NOOP("Commands", "Delete"), 250);
    putOnToolbar(commandIn(commands, ids::syntaxHighlighting), QT_TRANSLATE_NOOP("Commands", "Syntax"), 300);
    putOnToolbar(commandIn(commands, ids::wordWrap), QT_TRANSLATE_NOOP("Commands", "Wrap"), 310, false);
    putOnToolbar(commandIn(commands, ids::saveFile), QT_TRANSLATE_NOOP("Commands", "Save"), 190, false);

    Command findInFiles;
    findInFiles.id = edit_command_ids::findInFiles;
    findInFiles.caption = QT_TRANSLATE_NOOP("Commands", "Find &in Files...");
    findInFiles.description = QT_TRANSLATE_NOOP("Commands", "Finds the search text in several files.");
    findInFiles.sessionTypes = {SessionType::TextEdit};
    findInFiles.menuPath = {menus::search};
    findInFiles.menuPosition = 340;
    findInFiles.shortcuts = {QStringLiteral("Ctrl+Shift+F")};
    commands.push_back(findInFiles);

    Command font;
    font.id = edit_command_ids::font;
    font.caption = QT_TRANSLATE_NOOP("Commands", "Font");
    font.description = QT_TRANSLATE_NOOP("Commands", "Selects the font of the pane.");
    font.sessionTypes = {SessionType::TextEdit};
    font.kind = CommandKind::ActionWithMenu;
    font.menuPath = {menus::view};
    font.menuPosition = 441;
    font.inMenu = false;
    font.iconName = QStringLiteral("command-font");
    putOnToolbar(font, QT_TRANSLATE_NOOP("Commands", "Font"), 320);
    commands.push_back(font);
    return commands;
}

const CommandTableRegistrar registrar(textEditCommands());

} // namespace

} // namespace chrono_compare
