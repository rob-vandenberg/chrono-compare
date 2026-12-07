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

// --- Version ------------------------------------------------------------
// commands_text_patch.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

namespace {

namespace ids = text_command_ids;

std::vector<Command> textPatchCommands()
{
    const QStringList taken = QStringList{ids::openWith,        ids::copy,               ids::selectAll,
                                          ids::selectSection,   ids::nextDifference,     ids::previousDifference,
                                          ids::nextSection,     ids::previousSection,    ids::nextFiles,
                                          ids::previousFiles,   ids::find,               ids::findNext,
                                          ids::findPrevious,    ids::goTo,               ids::visibleWhitespace,
                                          ids::lineNumbers,     ids::syntaxHighlighting, ids::wordWrap,
                                          ids::displayFont,     ids::increaseFont,       ids::decreaseFont,
                                          ids::resetFont,       ids::sideBySide,         ids::overUnder,
                                          ids::thumbnail,       ids::textDetails,        ids::hexDetails,
                                          ids::alignmentDetails, ids::ruler}
        + bookmarkCommandIds();
    std::vector<Command> commands = textCommandsFor(SessionType::TextPatch, taken);
    putOnToolbar(commandIn(commands, ids::nextSection), QT_TRANSLATE_NOOP("Commands", "Next Section"), 200);
    putOnToolbar(commandIn(commands, ids::previousSection), QT_TRANSLATE_NOOP("Commands", "Prev Section"), 210);
    commandIn(commands, ids::nextFiles).description
        = QT_TRANSLATE_NOOP("Commands", "Opens the next pair of files with differences.");
    commandIn(commands, ids::previousFiles).description
        = QT_TRANSLATE_NOOP("Commands", "Opens the previous pair of files with differences.");

    // Disabled until applying is built.
    Command apply;
    apply.id = QStringLiteral("file.apply-patch");
    apply.caption = QT_TRANSLATE_NOOP("Commands", "A&pply Patch");
    apply.description = QT_TRANSLATE_NOOP("Commands", "Applies the patch file.");
    apply.sessionTypes = {SessionType::TextPatch};
    apply.menuPath = {menus::file};
    apply.menuPosition = 200;
    commands.push_back(apply);
    return commands;
}

const CommandTableRegistrar registrar(textPatchCommands());

} // namespace

} // namespace chrono_compare
