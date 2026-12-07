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

#include <algorithm>

// --- Version ------------------------------------------------------------
// commands_text_compare.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Open and save using a profile
// v0.0.16: Commands shared with the other views of text
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

namespace ids = text_command_ids;

constexpr const char* convertFile = QT_TRANSLATE_NOOP("Commands", "Con&vert File");
constexpr const char* lineEndings = QT_TRANSLATE_NOOP("Commands", "&Line Endings");
constexpr const char* toggleBookmark = QT_TRANSLATE_NOOP("Commands", "&Toggle Bookmark");
constexpr const char* goToBookmark = QT_TRANSLATE_NOOP("Commands", "Go to &Bookmark");
constexpr int bookmarkCount = 10;

Command command(const QString& id, const char* caption, const char* description, std::vector<const char*> menu,
                int position, const QStringList& shortcuts = {}, const QString& icon = {})
{
    Command made;
    made.id = id;
    made.caption = caption;
    made.description = description;
    made.sessionTypes = {SessionType::TextCompare};
    made.menuPath = std::move(menu);
    made.menuPosition = position;
    made.shortcuts = shortcuts;
    made.iconName = icon;
    return made;
}

Command hidden(Command command)
{
    command.inMenu = false;
    return command;
}

Command toggle(Command command)
{
    command.kind = CommandKind::Toggle;
    return command;
}

Command submenu(Command command)
{
    command.kind = CommandKind::Submenu;
    return command;
}

Command onToolbar(Command command, const char* caption, int position, bool shown = true)
{
    command.toolbarCaption = caption;
    command.toolbarPosition = position;
    command.onToolbar = shown;
    return command;
}

QString key(const char* text)
{
    return QString::fromLatin1(text);
}

std::vector<Command> sessionCommands()
{
    const std::vector<const char*> menu{menus::session};
    return {
        onToolbar(command(ids::swapSides, QT_TRANSLATE_NOOP("Commands", "S&wap Sides"),
                          QT_TRANSLATE_NOOP("Commands", "Exchanges the left and right files."), menu, 400, {},
                          key("command-swap-sides")),
                  QT_TRANSLATE_NOOP("Commands", "Swap"), 700),
        onToolbar(command(ids::reload, QT_TRANSLATE_NOOP("Commands", "&Reload Files"),
                          QT_TRANSLATE_NOOP("Commands",
                                            "Reloads the displayed files, prompting to save first if necessary."),
                          menu, 410, {key("F5")}, key("command-reload")),
                  QT_TRANSLATE_NOOP("Commands", "Reload"), 710),
        command(ids::recompare, QT_TRANSLATE_NOOP("Commands", "Recompare &Files"),
                QT_TRANSLATE_NOOP("Commands", "Recompares the displayed files, preserving edits."), menu, 420,
                {key("Ctrl+F5")}),
        command(ids::report, QT_TRANSLATE_NOOP("Commands", "Text Compare Re&port..."),
                QT_TRANSLATE_NOOP("Commands", "Produces the Text Compare report."), menu, 500),
        command(ids::info, QT_TRANSLATE_NOOP("Commands", "Te&xt Compare Info"),
                QT_TRANSLATE_NOOP("Commands", "Displays comparison statistics."), menu, 510, {key("Ctrl+I")}),
        submenu(command(ids::compareUsing, QT_TRANSLATE_NOOP("Commands", "Compare Files &Using"),
                        QT_TRANSLATE_NOOP("Commands", "Opens the displayed files in a new session of another type."),
                        menu, 600)),
        command(ids::mergeFiles, QT_TRANSLATE_NOOP("Commands", "Mer&ge Files"),
                QT_TRANSLATE_NOOP("Commands", "Opens a new Text Merge session of the displayed files."), menu, 610),
        command(ids::compareParents, QT_TRANSLATE_NOOP("Commands", "Compare P&arent Folders"),
                QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Compare session of the folders the files are in."),
                menu, 620),
    };
}

std::vector<Command> fileCommands()
{
    const std::vector<const char*> menu{menus::file};
    return {
        command(ids::openFile, QT_TRANSLATE_NOOP("Commands", "&Open File..."),
                QT_TRANSLATE_NOOP("Commands", "Opens an existing file into the current side."), menu, 100,
                {key("Ctrl+O")}, key("command-open-file")),
        hidden(command(ids::openUsingProfile, QT_TRANSLATE_NOOP("Commands", "Open File Using Profile..."),
                       QT_TRANSLATE_NOOP("Commands", "Opens an existing file into the picked pane using a profile."),
                       menu, 105)),
        command(ids::openClipboard, QT_TRANSLATE_NOOP("Commands", "Open &Clipboard"),
                QT_TRANSLATE_NOOP("Commands", "Loads the clipboard's text into the current side."), menu, 110,
                {key("Ctrl+Shift+V")}),
        submenu(command(ids::openWith, QT_TRANSLATE_NOOP("Commands", "Open &With"),
                        QT_TRANSLATE_NOOP("Commands", "Opens the current side's file in another program."), menu,
                        120)),
        onToolbar(command(ids::saveFile, QT_TRANSLATE_NOOP("Commands", "&Save File"),
                          QT_TRANSLATE_NOOP("Commands", "Saves the edited file of the current side."), menu, 130,
                          {key("Ctrl+S")}, key("command-save-file")),
                  QT_TRANSLATE_NOOP("Commands", "Save"), 720, false),
        command(ids::saveFileAs, QT_TRANSLATE_NOOP("Commands", "Save File &As..."),
                QT_TRANSLATE_NOOP("Commands", "Saves the file of the current side under a new name."), menu, 140,
                {key("F12")}),
        hidden(command(
            ids::saveUsingProfileAs, QT_TRANSLATE_NOOP("Commands", "Save File Using Profile As..."),
            QT_TRANSLATE_NOOP("Commands", "Saves the file from the picked pane with a new name using a profile."),
            menu, 145)),
    };
}

std::vector<Command> editCommands()
{
    const std::vector<const char*> menu{menus::edit};
    const std::vector<const char*> convert{menus::edit, convertFile};
    const std::vector<const char*> endings{menus::edit, convertFile, lineEndings};
    return {
        onToolbar(command(ids::undo, QT_TRANSLATE_NOOP("Commands", "&Undo"),
                          QT_TRANSLATE_NOOP("Commands", "Undoes the previous action."), menu, 100, {key("Ctrl+Z")},
                          key("command-undo")),
                  QT_TRANSLATE_NOOP("Commands", "Undo"), 520, false),
        onToolbar(command(ids::redo, QT_TRANSLATE_NOOP("Commands", "&Redo"),
                          QT_TRANSLATE_NOOP("Commands", "Redoes what was undone."), menu, 110,
                          {key("Ctrl+Y"), key("Ctrl+Shift+Z")}, key("command-redo")),
                  QT_TRANSLATE_NOOP("Commands", "Redo"), 530, false),
        toggle(command(ids::alignWith, QT_TRANSLATE_NOOP("Commands", "Ali&gn With..."),
                       QT_TRANSLATE_NOOP("Commands", "Puts the selected lines beside the line that is clicked next on "
                                                     "the other side."),
                       menu, 200, {key("F7")}, key("command-align-with"))),
        command(ids::isolate, QT_TRANSLATE_NOOP("Commands", "&Isolate"),
                QT_TRANSLATE_NOOP("Commands", "Aligns the files anew so that the selected lines are by themselves."),
                menu, 210),
        command(ids::replacement, QT_TRANSLATE_NOOP("Commands", "Replace&ment..."),
                QT_TRANSLATE_NOOP("Commands", "Adds an item to the replacements, from the current difference."), menu,
                220),
        onToolbar(command(ids::copyToSide, QT_TRANSLATE_NOOP("Commands", "Copy to &Right"),
                          QT_TRANSLATE_NOOP("Commands",
                                            "Copies the selected lines or the current section to the other side."),
                          menu, 230, {key("Ctrl+R")}, key("command-copy-right")),
                  QT_TRANSLATE_NOOP("Commands", "Copy"), 500),
        hidden(command(ids::copyToLeft, QT_TRANSLATE_NOOP("Commands", "Copy to Left"),
                       QT_TRANSLATE_NOOP("Commands", "Copies the selected lines or the current section to the left."),
                       menu, 232, {}, key("command-copy-left"))),
        hidden(command(ids::copyToRight, QT_TRANSLATE_NOOP("Commands", "Copy to Right"),
                       QT_TRANSLATE_NOOP("Commands", "Copies the selected lines or the current section to the right."),
                       menu, 234, {}, key("command-copy-right"))),
        command(ids::copyLineToSide, QT_TRANSLATE_NOOP("Commands", "Copy &Line to Right"),
                QT_TRANSLATE_NOOP("Commands", "Copies the current line to the other side."), menu, 240,
                {key("Ctrl+Shift+R")}, key("command-copy-line-right")),
        hidden(command(ids::copyLineToLeft, QT_TRANSLATE_NOOP("Commands", "Copy Line to Left"),
                       QT_TRANSLATE_NOOP("Commands", "Copies the current line to the left."), menu, 242, {},
                       key("command-copy-line-left"))),
        hidden(command(ids::copyLineToRight, QT_TRANSLATE_NOOP("Commands", "Copy Line to Right"),
                       QT_TRANSLATE_NOOP("Commands", "Copies the current line to the right."), menu, 244, {},
                       key("command-copy-line-right"))),
        command(ids::increaseIndent, QT_TRANSLATE_NOOP("Commands", "I&ncrease Indent"),
                QT_TRANSLATE_NOOP("Commands", "Increases the indentation of the selected lines."), menu, 250,
                {key("Ctrl+Shift+I")}),
        command(ids::decreaseIndent, QT_TRANSLATE_NOOP("Commands", "Decr&ease Indent"),
                QT_TRANSLATE_NOOP("Commands", "Decreases the indentation of the selected lines."), menu, 260,
                {key("Ctrl+Shift+U")}),
        command(ids::cut, QT_TRANSLATE_NOOP("Commands", "Cu&t"),
                QT_TRANSLATE_NOOP("Commands", "Moves the selection to the clipboard."), menu, 300, {key("Ctrl+X")},
                key("command-cut")),
        command(ids::copy, QT_TRANSLATE_NOOP("Commands", "&Copy"),
                QT_TRANSLATE_NOOP("Commands", "Copies the selection to the clipboard."), menu, 310, {key("Ctrl+C")},
                key("command-copy")),
        command(ids::paste, QT_TRANSLATE_NOOP("Commands", "&Paste"),
                QT_TRANSLATE_NOOP("Commands", "Inserts the clipboard's text."), menu, 320, {key("Ctrl+V")},
                key("command-paste")),
        command(ids::deleteSelection, QT_TRANSLATE_NOOP("Commands", "&Delete"),
                QT_TRANSLATE_NOOP("Commands", "Deletes the selection."), menu, 330, {}, key("command-delete")),
        hidden(command(ids::deleteLine, QT_TRANSLATE_NOOP("Commands", "Delete Line"),
                       QT_TRANSLATE_NOOP("Commands", "Deletes the current line."), menu, 340)),
        hidden(command(ids::deleteToStartOfLine, QT_TRANSLATE_NOOP("Commands", "Delete to Start of Line"),
                       QT_TRANSLATE_NOOP("Commands", "Deletes from the cursor to the beginning of the line."), menu,
                       342)),
        hidden(command(ids::deleteToEndOfLine, QT_TRANSLATE_NOOP("Commands", "Delete to End of Line"),
                       QT_TRANSLATE_NOOP("Commands", "Deletes from the cursor to the end of the line."), menu, 344)),
        hidden(command(ids::deleteWord, QT_TRANSLATE_NOOP("Commands", "Delete Word"),
                       QT_TRANSLATE_NOOP("Commands", "Deletes the word at the cursor."), menu, 346)),
        hidden(command(ids::deleteToStartOfWord, QT_TRANSLATE_NOOP("Commands", "Delete to Start of Word"),
                       QT_TRANSLATE_NOOP("Commands", "Deletes from the cursor to the beginning of the word."), menu,
                       348)),
        hidden(command(ids::deleteToEndOfWord, QT_TRANSLATE_NOOP("Commands", "Delete to End of Word"),
                       QT_TRANSLATE_NOOP("Commands", "Deletes from the cursor to the end of the word."), menu, 350)),
        hidden(command(ids::insertLineBefore, QT_TRANSLATE_NOOP("Commands", "Insert Line Before"),
                       QT_TRANSLATE_NOOP("Commands", "Inserts a blank line before the current line."), menu, 352)),
        hidden(command(ids::insertLineAfter, QT_TRANSLATE_NOOP("Commands", "Insert Line After"),
                       QT_TRANSLATE_NOOP("Commands", "Inserts a blank line after the current line."), menu, 354)),
        command(ids::selectAll, QT_TRANSLATE_NOOP("Commands", "Select &All"),
                QT_TRANSLATE_NOOP("Commands", "Selects all visible lines of the current side."), menu, 400,
                {key("Ctrl+A")}),
        command(ids::selectSection, QT_TRANSLATE_NOOP("Commands", "Select &Section"),
                QT_TRANSLATE_NOOP("Commands", "Selects all lines of the current section."), menu, 410,
                {key("Ctrl+D")}),
        command(ids::compareToClipboard, QT_TRANSLATE_NOOP("Commands", "Compare Selection to Clip&board"),
                QT_TRANSLATE_NOOP("Commands", "Compares the selected text with the clipboard in a new view."), menu,
                420),
        command(ids::trimTrailing, QT_TRANSLATE_NOOP("Commands", "&Trim Trailing Whitespace"),
                QT_TRANSLATE_NOOP("Commands", "Removes spaces and tabs at the end of lines."), convert, 500),
        command(ids::spacesToTabs, QT_TRANSLATE_NOOP("Commands", "&Leading Spaces to Tabs"),
                QT_TRANSLATE_NOOP("Commands", "Replaces spaces at the beginning of lines by tabs."), convert, 510),
        command(ids::tabsToSpaces, QT_TRANSLATE_NOOP("Commands", "Tabs to &Spaces"),
                QT_TRANSLATE_NOOP("Commands", "Replaces all tabs by spaces."), convert, 520),
        toggle(command(ids::endingsWindows, QT_TRANSLATE_NOOP("Commands", "To &Windows/DOS"),
                       QT_TRANSLATE_NOOP("Commands", "Gives every line the line ending of Windows."), endings, 530)),
        toggle(command(ids::endingsUnix, QT_TRANSLATE_NOOP("Commands", "To &Unix"),
                       QT_TRANSLATE_NOOP("Commands", "Gives every line the line ending of Unix."), endings, 540)),
        toggle(command(ids::endingsMac, QT_TRANSLATE_NOOP("Commands", "To &Macintosh"),
                       QT_TRANSLATE_NOOP("Commands", "Gives every line the line ending of the old Macintosh."),
                       endings, 550)),
        onToolbar(toggle(command(ids::fullEdit, QT_TRANSLATE_NOOP("Commands", "&Full Edit"),
                                 QT_TRANSLATE_NOOP("Commands", "Enables or disables typing in the panes."), menu, 560,
                                 {key("F2")}, key("command-edit"))),
                  QT_TRANSLATE_NOOP("Commands", "Edit"), 510),
    };
}

std::vector<Command> searchCommands()
{
    const std::vector<const char*> menu{menus::search};
    std::vector<Command> commands{
        command(ids::nextDifference, QT_TRANSLATE_NOOP("Commands", "Next &Difference"),
                QT_TRANSLATE_NOOP("Commands", "Goes to the next difference text."), menu, 100, {key("Ctrl+Shift+N")},
                key("command-next-difference")),
        command(ids::previousDifference, QT_TRANSLATE_NOOP("Commands", "Previous D&ifference"),
                QT_TRANSLATE_NOOP("Commands", "Goes to the previous difference text."), menu, 110,
                {key("Ctrl+Shift+P")}, key("command-previous-difference")),
        onToolbar(command(ids::nextSection, QT_TRANSLATE_NOOP("Commands", "&Next Difference Section"),
                          QT_TRANSLATE_NOOP("Commands", "Goes to the next difference section."), menu, 120,
                          {key("Ctrl+N")}, key("command-next-section")),
                  QT_TRANSLATE_NOOP("Commands", "Next Section"), 600),
        onToolbar(command(ids::previousSection, QT_TRANSLATE_NOOP("Commands", "&Previous Difference Section"),
                          QT_TRANSLATE_NOOP("Commands", "Goes to the previous difference section."), menu, 130,
                          {key("Ctrl+P")}, key("command-previous-section")),
                  QT_TRANSLATE_NOOP("Commands", "Prev Section"), 610),
        command(ids::nextFiles, QT_TRANSLATE_NOOP("Commands", "Next Difference Fi&les"),
                QT_TRANSLATE_NOOP("Commands", "Opens the folder session's next pair of files with differences."), menu,
                140),
        command(ids::previousFiles, QT_TRANSLATE_NOOP("Commands", "Previous Difference File&s"),
                QT_TRANSLATE_NOOP("Commands", "Opens the folder session's previous pair of files with differences."),
                menu, 150),
        command(ids::copyRightAndNext, QT_TRANSLATE_NOOP("Commands", "Copy File to Right and Open Next Difference"),
                QT_TRANSLATE_NOOP("Commands", "Copies the left file to the right and opens the folder session's next "
                                              "different files."),
                menu, 160),
        command(ids::copyLeftAndNext, QT_TRANSLATE_NOOP("Commands", "Copy File to Left and Open Next Difference"),
                QT_TRANSLATE_NOOP("Commands", "Copies the right file to the left and opens the folder session's next "
                                              "different files."),
                menu, 170),
        command(ids::nextReplacement, QT_TRANSLATE_NOOP("Commands", "Ne&xt Replacement"),
                QT_TRANSLATE_NOOP("Commands", "Goes to the next replacement text."), menu, 180,
                {key("Ctrl+Alt+Shift+N")}),
        command(ids::previousReplacement, QT_TRANSLATE_NOOP("Commands", "Previous Replacement"),
                QT_TRANSLATE_NOOP("Commands", "Goes to the previous replacement text."), menu, 190,
                {key("Ctrl+Alt+Shift+P")}),
        command(ids::nextEdit, QT_TRANSLATE_NOOP("Commands", "Next &Edit"),
                QT_TRANSLATE_NOOP("Commands", "Goes to the next edited line."), menu, 200),
        command(ids::previousEdit, QT_TRANSLATE_NOOP("Commands", "Previous Edit"),
                QT_TRANSLATE_NOOP("Commands", "Goes to the previous edited line."), menu, 210),
        command(ids::find, QT_TRANSLATE_NOOP("Commands", "&Find..."),
                QT_TRANSLATE_NOOP("Commands", "Searches for text."), menu, 300, {key("Ctrl+F")}, key("command-find")),
        command(ids::replace, QT_TRANSLATE_NOOP("Commands", "&Replace..."),
                QT_TRANSLATE_NOOP("Commands", "Replaces text."), menu, 310, {key("Ctrl+H")}),
        command(ids::findNext, QT_TRANSLATE_NOOP("Commands", "Find Nex&t"),
                QT_TRANSLATE_NOOP("Commands", "Finds the next occurrence of the search text."), menu, 320,
                {key("F3")}),
        command(ids::findPrevious, QT_TRANSLATE_NOOP("Commands", "Find Pre&vious"),
                QT_TRANSLATE_NOOP("Commands", "Finds the previous occurrence of the search text."), menu, 330,
                {key("Shift+F3")}),
        command(ids::goTo, QT_TRANSLATE_NOOP("Commands", "&Go To..."),
                QT_TRANSLATE_NOOP("Commands", "Goes to a line and column."), menu, 400, {key("Ctrl+G")}),
        command(ids::clearBookmarks, QT_TRANSLATE_NOOP("Commands", "&Clear Bookmarks"),
                QT_TRANSLATE_NOOP("Commands", "Removes all bookmarks."), menu, 530),
    };
    static constexpr std::array<const char*, bookmarkCount> captions{
        QT_TRANSLATE_NOOP("Commands", "Bookmark &0"), QT_TRANSLATE_NOOP("Commands", "Bookmark &1"),
        QT_TRANSLATE_NOOP("Commands", "Bookmark &2"), QT_TRANSLATE_NOOP("Commands", "Bookmark &3"),
        QT_TRANSLATE_NOOP("Commands", "Bookmark &4"), QT_TRANSLATE_NOOP("Commands", "Bookmark &5"),
        QT_TRANSLATE_NOOP("Commands", "Bookmark &6"), QT_TRANSLATE_NOOP("Commands", "Bookmark &7"),
        QT_TRANSLATE_NOOP("Commands", "Bookmark &8"), QT_TRANSLATE_NOOP("Commands", "Bookmark &9")};
    for (int number = 0; number < bookmarkCount; ++number) {
        const QString digit = QString::number(number);
        // A shifted digit arrives as the sign above it, which depends on the keyboard.
        commands.push_back(toggle(command(ids::toggleBookmark + digit, captions[size_t(number)],
                                          QT_TRANSLATE_NOOP("Commands", "Places a numbered marker on the current line."),
                                          {menus::search, toggleBookmark}, 500 + number,
                                          {QStringLiteral("Ctrl+Shift+") + digit})));
        commands.push_back(command(ids::goToBookmark + digit, captions[size_t(number)],
                                   QT_TRANSLATE_NOOP("Commands", "Goes to the bookmark."),
                                   {menus::search, goToBookmark}, 510 + number, {QStringLiteral("Ctrl+") + digit}));
    }
    return commands;
}

std::vector<Command> viewCommands()
{
    const std::vector<const char*> menu{menus::view};
    Command format = submenu(command(ids::format, QT_TRANSLATE_NOOP("Commands", "Format"),
                                     QT_TRANSLATE_NOOP("Commands", "Picks the file format."), menu, 390, {},
                                     key("command-format")));
    format.kind = CommandKind::ActionWithMenu;
    return {
        onToolbar(toggle(command(ids::showAll, QT_TRANSLATE_NOOP("Commands", "Show &All"),
                                 QT_TRANSLATE_NOOP("Commands", "Shows all lines, with or without differences."), menu,
                                 100, {}, key("command-show-all"))),
                  QT_TRANSLATE_NOOP("Commands", "All"), 200),
        onToolbar(toggle(command(ids::showDifferences, QT_TRANSLATE_NOOP("Commands", "Show &Differences"),
                                 QT_TRANSLATE_NOOP("Commands", "Shows only lines with differences."), menu, 110, {},
                                 key("command-show-differences"))),
                  QT_TRANSLATE_NOOP("Commands", "Diffs"), 210),
        onToolbar(toggle(command(ids::showSame, QT_TRANSLATE_NOOP("Commands", "Show &Same"),
                                 QT_TRANSLATE_NOOP("Commands", "Shows only lines without differences."), menu, 120, {},
                                 key("command-show-same"))),
                  QT_TRANSLATE_NOOP("Commands", "Same"), 220),
        hidden(toggle(command(ids::showNone, QT_TRANSLATE_NOOP("Commands", "Show None"),
                              QT_TRANSLATE_NOOP("Commands", "Hides all lines."), menu, 130))),
        onToolbar(toggle(command(ids::showContext, QT_TRANSLATE_NOOP("Commands", "Show &Context"),
                                 QT_TRANSLATE_NOOP("Commands", "Shows lines surrounding differences."), menu, 200, {},
                                 key("command-show-context"))),
                  QT_TRANSLATE_NOOP("Commands", "Context"), 300),
        onToolbar(toggle(command(ids::ignoreUnimportant,
                                 QT_TRANSLATE_NOOP("Commands", "Ignore &Unimportant Differences"),
                                 QT_TRANSLATE_NOOP("Commands", "Treats unimportant differences as same."), menu, 210,
                                 {}, key("command-ignore-unimportant"))),
                  QT_TRANSLATE_NOOP("Commands", "Minor"), 310),
        toggle(command(ids::ignored, QT_TRANSLATE_NOOP("Commands", "I&gnored"),
                       QT_TRANSLATE_NOOP("Commands",
                                         "Suppresses differences in the selected lines or the current section."),
                       menu, 300)),
        toggle(command(ids::visibleWhitespace, QT_TRANSLATE_NOOP("Commands", "Visible &Whitespace"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides visible spaces and tabs."), menu, 400)),
        toggle(command(ids::lineNumbers, QT_TRANSLATE_NOOP("Commands", "Line &Numbers"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides line numbers."), menu, 410)),
        toggle(command(ids::syntaxHighlighting, QT_TRANSLATE_NOOP("Commands", "Synta&x Highlighting"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides syntax highlighting."), menu, 420, {},
                       key("command-syntax"))),
        onToolbar(toggle(command(ids::wordWrap, QT_TRANSLATE_NOOP("Commands", "Word W&rap"),
                                 QT_TRANSLATE_NOOP("Commands", "Enables or disables wrapping long lines."), menu, 430,
                                 {}, key("command-word-wrap"))),
                  QT_TRANSLATE_NOOP("Commands", "Wrap"), 320, false),
        hidden(command(ids::displayFont, QT_TRANSLATE_NOOP("Commands", "Display Font..."),
                       QT_TRANSLATE_NOOP("Commands", "Selects the font of the panes."), menu, 440)),
        hidden(command(ids::increaseFont, QT_TRANSLATE_NOOP("Commands", "Increase Display Font Size"),
                       QT_TRANSLATE_NOOP("Commands", "Increases the font size."), menu, 442, {key("Ctrl++")})),
        hidden(command(ids::decreaseFont, QT_TRANSLATE_NOOP("Commands", "Decrease Display Font Size"),
                       QT_TRANSLATE_NOOP("Commands", "Decreases the font size."), menu, 444, {key("Ctrl+-")})),
        hidden(command(ids::resetFont, QT_TRANSLATE_NOOP("Commands", "Reset Display Font Size"),
                       QT_TRANSLATE_NOOP("Commands", "Resets the font size."), menu, 446)),
        toggle(command(ids::sideBySide, QT_TRANSLATE_NOOP("Commands", "Side-&by-Side Layout"),
                       QT_TRANSLATE_NOOP("Commands", "Arranges the panes left and right of each other."), menu, 500,
                       {}, key("command-side-by-side"))),
        toggle(command(ids::overUnder, QT_TRANSLATE_NOOP("Commands", "&Over-Under Layout"),
                       QT_TRANSLATE_NOOP("Commands", "Arranges the panes above and below each other."), menu, 510, {},
                       key("command-over-under"))),
        toggle(command(ids::thumbnail, QT_TRANSLATE_NOOP("Commands", "T&humbnail"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides the thumbnail at the left of the view."), menu,
                       520)),
        toggle(command(ids::textDetails, QT_TRANSLATE_NOOP("Commands", "T&ext Details"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides the text details at the bottom of the view."),
                       menu, 530)),
        toggle(command(ids::hexDetails, QT_TRANSLATE_NOOP("Commands", "&Hex Details"),
                       QT_TRANSLATE_NOOP("Commands",
                                         "Shows or hides the hexadecimal details at the bottom of the view."),
                       menu, 540)),
        toggle(command(ids::alignmentDetails, QT_TRANSLATE_NOOP("Commands", "Al&ignment Details"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides the alignment details at the bottom of the view."),
                       menu, 550)),
        toggle(command(ids::ruler, QT_TRANSLATE_NOOP("Commands", "Ru&ler"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides the ruler of the line details."), menu, 560)),
        toggle(command(ids::fileInfo, QT_TRANSLATE_NOOP("Commands", "&File Info"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides what is told about the files above the panes."),
                       menu, 570)),
        onToolbar(hidden(format), QT_TRANSLATE_NOOP("Commands", "Format"), 410),
    };
}

std::vector<Command> allCommands()
{
    std::vector<Command> all;
    for (const std::vector<Command>& part :
         {sessionCommands(), fileCommands(), editCommands(), searchCommands(), viewCommands()}) {
        all.insert(all.end(), part.begin(), part.end());
    }
    return all;
}

const CommandTableRegistrar registrar(allCommands());

} // namespace

std::vector<Command> textCommandsFor(SessionType type, const QStringList& ids)
{
    std::vector<Command> commands = allCommands();
    std::erase_if(commands, [&ids](const Command& command) { return !ids.contains(command.id); });
    for (Command& command : commands) {
        command.sessionTypes = {type};
        command.toolbarPosition = 0;
        command.onToolbar = false;
    }
    return commands;
}

QStringList bookmarkCommandIds()
{
    QStringList list{ids::clearBookmarks};
    for (int number = 0; number < bookmarkCount; ++number) {
        list.append(ids::toggleBookmark + QString::number(number));
        list.append(ids::goToBookmark + QString::number(number));
    }
    return list;
}

Command& commandIn(std::vector<Command>& commands, const QString& id)
{
    return *std::ranges::find(commands, id, &Command::id);
}

void putOnToolbar(Command& command, const char* caption, int position, bool shown)
{
    command.toolbarCaption = caption;
    command.toolbarPosition = position;
    command.onToolbar = shown;
}

} // namespace chrono_compare
