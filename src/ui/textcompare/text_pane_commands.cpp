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

#include "textcompare/text_pane_commands.h"

#include "frame/command_icon.h"
#include "frame/command_registry.h"
#include "textcompare/text_compare_command_ids.h"
#include "textdocument/document_operations.h"
#include "textdocument/line_bookmarks.h"

#include <QHash>
#include <QMenu>

// --- Version ------------------------------------------------------------
// text_pane_commands.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

namespace ids = text_command_ids;

namespace {

struct PaneCommand
{
    QString id;
    void (TextPane::*run)();
    bool changes;
};

const QList<PaneCommand>& paneCommands()
{
    static const QList<PaneCommand> commands{
        {ids::undo, &TextPane::undo, true},
        {ids::redo, &TextPane::redo, true},
        {ids::cut, &TextPane::cut, true},
        {ids::copy, &TextPane::copy, false},
        {ids::paste, &TextPane::paste, true},
        {ids::deleteSelection, &TextPane::deleteSelection, true},
        {ids::deleteLine, &TextPane::deleteLine, true},
        {ids::deleteToStartOfLine, &TextPane::deleteToStartOfLine, true},
        {ids::deleteToEndOfLine, &TextPane::deleteToEndOfLine, true},
        {ids::deleteWord, &TextPane::deleteWord, true},
        {ids::deleteToStartOfWord, &TextPane::deleteToStartOfWord, true},
        {ids::deleteToEndOfWord, &TextPane::deleteToEndOfWord, true},
        {ids::insertLineBefore, &TextPane::insertLineBefore, true},
        {ids::insertLineAfter, &TextPane::insertLineAfter, true},
        {ids::increaseIndent, &TextPane::increaseIndent, true},
        {ids::decreaseIndent, &TextPane::decreaseIndent, true},
        {ids::selectAll, &TextPane::selectAll, false},
        {ids::nextEdit, &TextPane::goToNextEdit, false},
        {ids::previousEdit, &TextPane::goToPreviousEdit, false},
        {ids::increaseFont, &TextPane::zoomIn, false},
        {ids::decreaseFont, &TextPane::zoomOut, false},
        {ids::resetFont, &TextPane::resetZoom, false},
    };
    return commands;
}

const QHash<QString, LineEnding>& endingCommands()
{
    static const QHash<QString, LineEnding> commands{{ids::endingsWindows, LineEnding::CarriageReturnLineFeed},
                                                     {ids::endingsUnix, LineEnding::LineFeed},
                                                     {ids::endingsMac, LineEnding::CarriageReturn}};
    return commands;
}

} // namespace

int bookmarkNumber(const QString& id, const QString& start)
{
    return id.startsWith(start) && id.size() == start.size() + 1 ? id.back().digitValue() : -1;
}

std::optional<CommandState> paneCommandState(const TextPane& pane, const QString& id)
{
    const bool writable = !pane.isReadOnly();
    if (id == ids::undo || id == ids::redo) {
        return CommandState{.enabled = writable
                                && (id == ids::undo ? pane.document().canUndo() : pane.document().canRedo())};
    }
    if (id == ids::cut || id == ids::deleteSelection) {
        return CommandState{.enabled = writable && pane.hasSelection()};
    }
    if (id == ids::copy) {
        return CommandState{.enabled = pane.hasSelection()};
    }
    if (id == ids::nextEdit || id == ids::previousEdit) {
        return CommandState{.enabled = pane.document().isModified()};
    }
    if (id == ids::trimTrailing || id == ids::spacesToTabs || id == ids::tabsToSpaces) {
        return CommandState{.enabled = writable};
    }
    if (const auto ending = endingCommands().constFind(id); ending != endingCommands().constEnd()) {
        return CommandState{.enabled = writable, .checked = pane.document().newLineEnding() == *ending};
    }
    if (const int number = bookmarkNumber(id, ids::toggleBookmark); number >= 0 && pane.bookmarks() != nullptr) {
        return CommandState{.checked = pane.bookmarks()->line(number) >= 0};
    }
    if (const int number = bookmarkNumber(id, ids::goToBookmark); number >= 0 && pane.bookmarks() != nullptr) {
        return CommandState{.enabled = pane.bookmarks()->line(number) >= 0};
    }
    if (id == ids::clearBookmarks) {
        return CommandState{};
    }
    for (const PaneCommand& command : paneCommands()) {
        if (command.id == id) {
            return CommandState{.enabled = writable || !command.changes};
        }
    }
    return std::nullopt;
}

bool runPaneCommand(TextPane& pane, const QString& id)
{
    const std::optional<CommandState> state = paneCommandState(pane, id);
    if (!state) {
        return false;
    }
    if (!state->enabled) {
        return true;
    }
    TextDocument& document = pane.document();
    if (id == ids::trimTrailing) {
        trimTrailingWhitespace(document);
    } else if (id == ids::spacesToTabs) {
        convertLeadingSpacesToTabs(document, pane.settings().tabStop);
    } else if (id == ids::tabsToSpaces) {
        convertTabsToSpaces(document, pane.settings().tabStop);
    } else if (endingCommands().contains(id)) {
        convertLineEndings(document, endingCommands().value(id));
    } else if (id == ids::clearBookmarks) {
        if (pane.bookmarks() != nullptr) {
            pane.bookmarks()->clear();
        }
    } else if (const int number = bookmarkNumber(id, ids::toggleBookmark); number >= 0) {
        pane.toggleBookmark(number);
    } else if (const int target = bookmarkNumber(id, ids::goToBookmark); target >= 0) {
        pane.goToBookmark(target);
    } else {
        for (const PaneCommand& command : paneCommands()) {
            if (command.id == id) {
                (pane.*command.run)();
            }
        }
    }
    return true;
}

QMenu* createContextMenu(QWidget* parent, CommandTarget& target, SessionType type, const QList<QStringList>& groups,
                         const std::function<void()>& afterwards)
{
    auto* menu = new QMenu(parent);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (const QStringList& group : groups) {
        if (!menu->isEmpty()) {
            menu->addSeparator();
        }
        for (const QString& id : group) {
            const Command* command = CommandRegistry::instance().find(type, id);
            const CommandState state = target.commandState(id).value_or(CommandState{.enabled = false});
            if (command == nullptr || !state.visible) {
                continue;
            }
            const QString caption = state.caption.isEmpty() ? commandText(command->caption) : state.caption;
            if (command->kind == CommandKind::Submenu) {
                target.fillCommandMenu(id, *menu->addMenu(caption));
                continue;
            }
            QAction* action
                = menu->addAction(artIcon(state.iconName.isEmpty() ? command->iconName : state.iconName), caption);
            action->setEnabled(state.enabled);
            if (command->kind == CommandKind::Toggle) {
                action->setCheckable(true);
                action->setChecked(state.checked);
            }
            QObject::connect(action, &QAction::triggered, parent, [&target, id, afterwards](bool checked) {
                target.runCommand(id, checked);
                afterwards();
            });
        }
    }
    return menu;
}

} // namespace chrono_compare
