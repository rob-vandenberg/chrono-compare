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
#include "textmerge/text_merge_command_ids.h"

// --- Version ------------------------------------------------------------
// commands_text_merge.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

namespace {

namespace ids = text_command_ids;
namespace own = merge_command_ids;

Command command(const QString& id, const char* caption, const char* description, const char* menu, int position,
                const char* shortcut = "", const char* icon = "", CommandKind kind = CommandKind::Action)
{
    Command made;
    made.id = id;
    made.caption = caption;
    made.description = description;
    made.sessionTypes = {SessionType::TextMerge};
    made.kind = kind;
    made.menuPath = {menu};
    made.menuPosition = position;
    made.iconName = QString::fromLatin1(icon);
    if (*shortcut != '\0') {
        made.shortcuts = {QString::fromLatin1(shortcut)};
    }
    return made;
}

std::vector<Command> takenCommands()
{
    const QStringList taken = QStringList{ids::swapSides,      ids::reload,          ids::recompare,
                                          ids::info,           ids::openFile,        ids::openClipboard,
                                          ids::openWith,       ids::saveFile,        ids::saveFileAs,
                                          ids::undo,           ids::redo,            ids::alignWith,
                                          ids::isolate,        ids::increaseIndent,  ids::decreaseIndent,
                                          ids::cut,            ids::copy,            ids::paste,
                                          ids::deleteSelection, ids::deleteLine,     ids::deleteToStartOfLine,
                                          ids::deleteToEndOfLine, ids::deleteWord,   ids::deleteToStartOfWord,
                                          ids::deleteToEndOfWord, ids::insertLineBefore,
                                          ids::insertLineAfter, ids::selectAll,      ids::selectSection,
                                          ids::compareToClipboard, ids::fullEdit,    ids::nextDifference,
                                          ids::previousDifference, ids::nextSection, ids::previousSection,
                                          ids::nextFiles,      ids::previousFiles,   ids::nextEdit,
                                          ids::previousEdit,   ids::find,            ids::replace,
                                          ids::findNext,       ids::findPrevious,    ids::goTo,
                                          ids::showAll,        ids::showNone,        ids::showContext,
                                          ids::ignoreUnimportant, ids::ignored,      ids::visibleWhitespace,
                                          ids::lineNumbers,    ids::syntaxHighlighting, ids::wordWrap,
                                          ids::displayFont,    ids::increaseFont,    ids::decreaseFont,
                                          ids::resetFont,      ids::sideBySide,      ids::overUnder,
                                          ids::thumbnail,      ids::textDetails,     ids::hexDetails,
                                          ids::ruler,          ids::fileInfo,        ids::format}
        + bookmarkCommandIds();
    std::vector<Command> commands = textCommandsFor(SessionType::TextMerge, taken);
    commandIn(commands, ids::info).caption = QT_TRANSLATE_NOOP("Commands", "Te&xt Merge Info");
    commandIn(commands, ids::info).description = QT_TRANSLATE_NOOP("Commands", "Displays merge statistics.");
    commandIn(commands, ids::showAll).description
        = QT_TRANSLATE_NOOP("Commands", "Shows all lines, changed and unchanged.");
    commandIn(commands, ids::showNone).menuPosition = 170;
    commandIn(commands, ids::nextDifference).menuPosition = 106;
    commandIn(commands, ids::alignWith).description = QT_TRANSLATE_NOOP(
        "Commands", "Puts the current line beside the line that is clicked next in another pane.");
    commandIn(commands, ids::nextEdit).description
        = QT_TRANSLATE_NOOP("Commands", "Goes to the next lines of the output that were edited.");
    commandIn(commands, ids::previousEdit).description
        = QT_TRANSLATE_NOOP("Commands", "Goes to the previous lines of the output that were edited.");
    putOnToolbar(commandIn(commands, ids::showAll), QT_TRANSLATE_NOOP("Commands", "All"), 200);
    putOnToolbar(commandIn(commands, ids::showContext), QT_TRANSLATE_NOOP("Commands", "Context"), 300);
    putOnToolbar(commandIn(commands, ids::ignoreUnimportant), QT_TRANSLATE_NOOP("Commands", "Minor"), 310);
    putOnToolbar(commandIn(commands, ids::wordWrap), QT_TRANSLATE_NOOP("Commands", "Wrap"), 320, false);
    putOnToolbar(commandIn(commands, ids::format), QT_TRANSLATE_NOOP("Commands", "Format"), 410);
    putOnToolbar(commandIn(commands, ids::fullEdit), QT_TRANSLATE_NOOP("Commands", "Edit"), 600);
    putOnToolbar(commandIn(commands, ids::swapSides), QT_TRANSLATE_NOOP("Commands", "Swap"), 800);
    putOnToolbar(commandIn(commands, ids::reload), QT_TRANSLATE_NOOP("Commands", "Reload"), 810);
    putOnToolbar(commandIn(commands, ids::saveFile), QT_TRANSLATE_NOOP("Commands", "Save"), 820, false);
    return commands;
}

std::vector<Command> editCommands()
{
    const auto edit = [](const QString& id, const char* caption, const char* description, int position,
                         const char* shortcut = "", const char* icon = "") {
        return command(id, caption, description, menus::edit, position, shortcut, icon);
    };
    std::vector<Command> commands{
        command(own::conflict, QT_TRANSLATE_NOOP("Commands", "Con&flict"),
                QT_TRANSLATE_NOOP("Commands", "Clears or sets the conflict of the selected lines or the current section."),
                menus::edit, 222, "", "merge-conflict", CommandKind::Toggle),
        edit(own::takeLeft, QT_TRANSLATE_NOOP("Commands", "Take &Left"),
             QT_TRANSLATE_NOOP("Commands", "Takes the selected lines or the current section from the left."), 224,
             "Ctrl+L", "merge-take-left"),
        edit(own::takeCenter, QT_TRANSLATE_NOOP("Commands", "Take C&enter"),
             QT_TRANSLATE_NOOP("Commands", "Takes the selected lines or the current section from the center."), 226, "",
             "merge-take-center"),
        edit(own::takeRight, QT_TRANSLATE_NOOP("Commands", "Take &Right"),
             QT_TRANSLATE_NOOP("Commands", "Takes the selected lines or the current section from the right."), 228,
             "Ctrl+R", "merge-take-right"),
        edit(own::takeLeftRight, QT_TRANSLATE_NOOP("Commands", "Take Left Then Right"),
             QT_TRANSLATE_NOOP("Commands", "Takes both sides, the left one first."), 230, "Ctrl+B"),
        edit(own::takeRightLeft, QT_TRANSLATE_NOOP("Commands", "Take Right Then Left"),
             QT_TRANSLATE_NOOP("Commands", "Takes both sides, the right one first."), 232, "Ctrl+Shift+B"),
        edit(own::takeLeftLine, QT_TRANSLATE_NOOP("Commands", "Take Left Line"),
             QT_TRANSLATE_NOOP("Commands", "Takes the current line from the left."), 234, "Ctrl+Shift+L"),
        edit(own::takeCenterLine, QT_TRANSLATE_NOOP("Commands", "Take Center Line"),
             QT_TRANSLATE_NOOP("Commands", "Takes the current line from the center."), 236),
        edit(own::takeRightLine, QT_TRANSLATE_NOOP("Commands", "Take Right Line"),
             QT_TRANSLATE_NOOP("Commands", "Takes the current line from the right."), 238, "Ctrl+Shift+R"),
    };
    putOnToolbar(commandIn(commands, own::conflict), QT_TRANSLATE_NOOP("Commands", "Conflict"), 500);
    putOnToolbar(commandIn(commands, own::takeLeft), QT_TRANSLATE_NOOP("Commands", "Left"), 510);
    putOnToolbar(commandIn(commands, own::takeCenter), QT_TRANSLATE_NOOP("Commands", "Center"), 520);
    putOnToolbar(commandIn(commands, own::takeRight), QT_TRANSLATE_NOOP("Commands", "Right"), 530);
    return commands;
}

std::vector<Command> searchCommands()
{
    const auto search = [](const QString& id, const char* caption, const char* description, int position,
                           const char* shortcut = "", const char* icon = "") {
        return command(id, caption, description, menus::search, position, shortcut, icon);
    };
    std::vector<Command> commands{
        search(own::clearConflictNext, QT_TRANSLATE_NOOP("Commands", "Clear Conflict Section, Next"),
               QT_TRANSLATE_NOOP("Commands", "Clears the conflict of the current section and goes to the next one."),
               100),
        search(own::nextConflict, QT_TRANSLATE_NOOP("Commands", "Next &Conflict Section"),
               QT_TRANSLATE_NOOP("Commands", "Goes to the next conflict section."), 102, "Alt+N", "merge-next-conflict"),
        search(own::previousConflict, QT_TRANSLATE_NOOP("Commands", "Previous C&onflict Section"),
               QT_TRANSLATE_NOOP("Commands", "Goes to the previous conflict section."), 104, "Alt+P",
               "merge-previous-conflict"),
        search(own::takeLeftFileNext, QT_TRANSLATE_NOOP("Commands", "Take Left File and Open Next Difference"),
               QT_TRANSLATE_NOOP("Commands", "Takes the whole left file and opens the folder session's next files."),
               160),
        search(own::takeRightFileNext, QT_TRANSLATE_NOOP("Commands", "Take Right File and Open Next Difference"),
               QT_TRANSLATE_NOOP("Commands", "Takes the whole right file and opens the folder session's next files."),
               170),
        search(own::nextLeftTaken, QT_TRANSLATE_NOOP("Commands", "Next Left Taken"),
               QT_TRANSLATE_NOOP("Commands", "Goes to the next lines that were taken from the left."), 180),
        search(own::previousLeftTaken, QT_TRANSLATE_NOOP("Commands", "Previous Left Taken"),
               QT_TRANSLATE_NOOP("Commands", "Goes to the previous lines that were taken from the left."), 182),
        search(own::nextRightTaken, QT_TRANSLATE_NOOP("Commands", "Next Right Taken"),
               QT_TRANSLATE_NOOP("Commands", "Goes to the next lines that were taken from the right."), 184),
        search(own::previousRightTaken, QT_TRANSLATE_NOOP("Commands", "Previous Right Taken"),
               QT_TRANSLATE_NOOP("Commands", "Goes to the previous lines that were taken from the right."), 186),
    };
    putOnToolbar(commandIn(commands, own::nextConflict), QT_TRANSLATE_NOOP("Commands", "Next Conflict"), 700);
    putOnToolbar(commandIn(commands, own::previousConflict), QT_TRANSLATE_NOOP("Commands", "Prev Conflict"), 710);
    return commands;
}

std::vector<Command> viewCommands()
{
    const auto toggle = [](const QString& id, const char* caption, const char* description, int position,
                           const char* icon = "") {
        return command(id, caption, description, menus::view, position, "", icon, CommandKind::Toggle);
    };
    std::vector<Command> commands{
        toggle(own::showChanges, QT_TRANSLATE_NOOP("Commands", "Show &Changes"),
               QT_TRANSLATE_NOOP("Commands", "Shows same change, left change, right change, different change and "
                                             "conflict lines."),
               110, "command-show-differences"),
        toggle(own::showConflicts, QT_TRANSLATE_NOOP("Commands", "Show Con&flicts"),
               QT_TRANSLATE_NOOP("Commands", "Shows conflict lines."), 120, "merge-conflict"),
        toggle(own::showLeftChanges, QT_TRANSLATE_NOOP("Commands", "Show &Left Changes"),
               QT_TRANSLATE_NOOP("Commands", "Shows same change, left change, different change and conflict lines."),
               130, "merge-take-left"),
        toggle(own::showRightChanges, QT_TRANSLATE_NOOP("Commands", "Show &Right Changes"),
               QT_TRANSLATE_NOOP("Commands", "Shows same change, right change, different change and conflict lines."),
               140, "merge-take-right"),
        toggle(own::showMergeable, QT_TRANSLATE_NOOP("Commands", "Show &Mergeable"),
               QT_TRANSLATE_NOOP("Commands", "Shows same change, left change, right change and different change lines."),
               150),
        toggle(own::showUnchanged, QT_TRANSLATE_NOOP("Commands", "Show &Unchanged"),
               QT_TRANSLATE_NOOP("Commands", "Shows unchanged lines."), 160, "command-show-same"),
        toggle(own::ignoreSame, QT_TRANSLATE_NOOP("Commands", "Ignore &Same Changes"),
               QT_TRANSLATE_NOOP("Commands", "Treats same changes as same."), 220),
        toggle(own::favorLeft, QT_TRANSLATE_NOOP("Commands", "Favor Left Changes"),
               QT_TRANSLATE_NOOP("Commands", "Suppresses highlighting of left-only changes in the output."), 230),
        toggle(own::favorRight, QT_TRANSLATE_NOOP("Commands", "Favor Right Changes"),
               QT_TRANSLATE_NOOP("Commands", "Suppresses highlighting of right-only changes in the output."), 240),
        toggle(own::detached, QT_TRANSLATE_NOOP("Commands", "De&tached Output Pane"),
               QT_TRANSLATE_NOOP("Commands", "Shows the output pane in a separate window."), 515, "command-new-window"),
        toggle(own::centerPane, QT_TRANSLATE_NOOP("Commands", "C&enter Pane"),
               QT_TRANSLATE_NOOP("Commands", "Shows or hides the center pane."), 525),
    };
    putOnToolbar(commandIn(commands, own::showUnchanged), QT_TRANSLATE_NOOP("Commands", "Same"), 220);
    Command diffs = command(own::diffs, QT_TRANSLATE_NOOP("Commands", "Changes"),
                            QT_TRANSLATE_NOOP("Commands", "Picks which changes are shown."), menus::view, 111, "",
                            "command-show-differences", CommandKind::ActionWithMenu);
    diffs.inMenu = false;
    putOnToolbar(diffs, QT_TRANSLATE_NOOP("Commands", "Diffs"), 210);
    commands.push_back(diffs);
    return commands;
}

std::vector<Command> textMergeCommands()
{
    std::vector<Command> all = takenCommands();
    for (const std::vector<Command>& part : {editCommands(), searchCommands(), viewCommands()}) {
        all.insert(all.end(), part.begin(), part.end());
    }
    all.push_back(command(own::compareToOutput, QT_TRANSLATE_NOOP("Commands", "Compare to &Output"),
                          QT_TRANSLATE_NOOP("Commands", "Compares a file with the saved output in a new session."),
                          menus::session, 600, "", "", CommandKind::Submenu));
    all.push_back(command(own::mergeParents, QT_TRANSLATE_NOOP("Commands", "Merge P&arent Folders"),
                          QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Merge session of the folders the files are "
                                                        "in."),
                          menus::session, 610));
    return all;
}

const CommandTableRegistrar registrar(textMergeCommands());

} // namespace

} // namespace chrono_compare
