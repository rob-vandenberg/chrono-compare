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
#include "mediacompare/media_command_ids.h"

// --- Version ------------------------------------------------------------
// commands_media_compare.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

namespace ids = media_command_ids;

Command command(const QString& id, const char* caption, const char* description, const char* menu, int position,
                const QStringList& shortcuts = {}, const char* icon = "")
{
    Command made;
    made.id = id;
    made.caption = caption;
    made.description = description;
    made.sessionTypes = {SessionType::MediaCompare};
    made.menuPath = {menu};
    made.menuPosition = position;
    made.shortcuts = shortcuts;
    made.iconName = QString::fromLatin1(icon);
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

Command onToolbar(Command command, const char* caption, int position)
{
    command.toolbarCaption = caption;
    command.toolbarPosition = position;
    command.onToolbar = true;
    return command;
}

Command displayFilter(Command command, const char* caption, int position)
{
    command.kind = CommandKind::Toggle;
    command.toolbarCaption = caption;
    command.toolbarPosition = position;
    command.displayFilterModes = {DisplayFilterMode::DropDown, DisplayFilterMode::Favorites,
                                  DisplayFilterMode::Toggles};
    return command;
}

QStringList keys(const char* key)
{
    return {QString::fromLatin1(key)};
}

std::vector<Command> sessionMenu()
{
    const char* menu = menus::session;
    return {
        onToolbar(command(ids::swapSides, QT_TRANSLATE_NOOP("Commands", "S&wap Sides"),
                          QT_TRANSLATE_NOOP("Commands", "Exchanges the left and right files."), menu, 400, {},
                          "command-swap-sides"),
                  QT_TRANSLATE_NOOP("Commands", "Swap"), 700),
        onToolbar(command(ids::reload, QT_TRANSLATE_NOOP("Commands", "&Reload Files"),
                          QT_TRANSLATE_NOOP("Commands", "Reloads the displayed files."), menu, 410, keys("F5"),
                          "command-reload"),
                  QT_TRANSLATE_NOOP("Commands", "Reload"), 710),
        command(ids::recompare, QT_TRANSLATE_NOOP("Commands", "Reco&mpare Files"),
                QT_TRANSLATE_NOOP("Commands", "Recompares the displayed files without reloading."), menu, 420,
                keys("Ctrl+F5"), "hex-recompare"),
        command(ids::report, QT_TRANSLATE_NOOP("Commands", "Media Compare Re&port..."),
                QT_TRANSLATE_NOOP("Commands", "Produces the Media Compare report."), menu, 500),
        command(ids::info, QT_TRANSLATE_NOOP("Commands", "Media Compare In&fo"),
                QT_TRANSLATE_NOOP("Commands", "Displays comparison statistics."), menu, 510, keys("Ctrl+I"),
                "hex-info"),
        onToolbar(command(ids::playBoth, QT_TRANSLATE_NOOP("Commands", "Pla&y Both"),
                          QT_TRANSLATE_NOOP("Commands", "Plays both audio tracks."), menu, 550, {},
                          "media-play-both"),
                  QT_TRANSLATE_NOOP("Commands", "Play2"), 720),
        submenu(command(ids::compareUsing, QT_TRANSLATE_NOOP("Commands", "Compare Files &Using"),
                        QT_TRANSLATE_NOOP("Commands", "Opens the displayed files in a new session using a different "
                                                      "class of file view."),
                        menu, 600)),
        command(ids::compareParents, QT_TRANSLATE_NOOP("Commands", "Compare Parent Fol&ders"),
                QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Compare session based on the parent folders of the "
                                              "currently loaded files."),
                menu, 610),
    };
}

std::vector<Command> fileMenu()
{
    const char* menu = menus::file;
    Command open = command(ids::openFile, QT_TRANSLATE_NOOP("Commands", "&Open File..."),
                           QT_TRANSLATE_NOOP("Commands", "Opens an existing file into the picked pane."), menu, 100,
                           keys("Ctrl+O"), "command-open-file");
    open.toolbarPosition = 40;
    return {
        open,
        hidden(command(ids::openOnFileSystem, QT_TRANSLATE_NOOP("Commands", "Open File on File System..."),
                       QT_TRANSLATE_NOOP("Commands", "Opens an existing local file into the picked pane."), menu, 110,
                       {}, "command-open-file")),
        hidden(command(ids::openUsingProfile, QT_TRANSLATE_NOOP("Commands", "Open File Using Profile..."),
                       QT_TRANSLATE_NOOP("Commands", "Opens an existing file into the picked pane using a profile."),
                       menu, 120)),
        command(ids::play, QT_TRANSLATE_NOOP("Commands", "&Play"),
                QT_TRANSLATE_NOOP("Commands", "Plays audio track."), menu, 130, {}, "media-play"),
        submenu(command(ids::openWith, QT_TRANSLATE_NOOP("Commands", "Open &With"),
                        QT_TRANSLATE_NOOP("Commands", "Opens the picked pane's file in one of the external Open With "
                                                      "applications."),
                        menu, 140)),
    };
}

std::vector<Command> editMenu()
{
    const char* menu = menus::edit;
    return {
        command(ids::copy, QT_TRANSLATE_NOOP("Commands", "&Copy"),
                QT_TRANSLATE_NOOP("Commands", "Copies selection to the Clipboard."), menu, 100, keys("Ctrl+C"),
                "command-copy"),
        command(ids::selectAll, QT_TRANSLATE_NOOP("Commands", "Select &All"),
                QT_TRANSLATE_NOOP("Commands", "Selects all visible items in the current pane."), menu, 200,
                keys("Ctrl+A")),
    };
}

std::vector<Command> searchMenu()
{
    const char* menu = menus::search;
    return {
        onToolbar(command(ids::nextDifference, QT_TRANSLATE_NOOP("Commands", "&Next Difference Item"),
                          QT_TRANSLATE_NOOP("Commands", "Positions at next difference item."), menu, 100,
                          keys("Ctrl+N"), "command-next-difference"),
                  QT_TRANSLATE_NOOP("Commands", "Next Diff"), 600),
        onToolbar(command(ids::previousDifference, QT_TRANSLATE_NOOP("Commands", "&Previous Difference Item"),
                          QT_TRANSLATE_NOOP("Commands", "Positions at previous difference item."), menu, 110,
                          keys("Ctrl+P"), "command-previous-difference"),
                  QT_TRANSLATE_NOOP("Commands", "Prev Diff"), 610),
        command(ids::nextDifferenceFiles, QT_TRANSLATE_NOOP("Commands", "Ne&xt Difference Files"),
                QT_TRANSLATE_NOOP("Commands", "Opens the parent folder session's next pair of files with "
                                              "differences."),
                menu, 150),
        command(ids::previousDifferenceFiles, QT_TRANSLATE_NOOP("Commands", "Previo&us Difference Files"),
                QT_TRANSLATE_NOOP("Commands", "Opens the parent folder session's previous pair of files with "
                                              "differences."),
                menu, 152),
        command(ids::copyRightOpenNext,
                QT_TRANSLATE_NOOP("Commands", "Copy File to Right and Open Next Difference"),
                QT_TRANSLATE_NOOP("Commands", "Copies the entire left-side file to the right and opens the folder "
                                              "session's next different files."),
                menu, 154),
        command(ids::copyLeftOpenNext, QT_TRANSLATE_NOOP("Commands", "Copy File to Left and Open Next Difference"),
                QT_TRANSLATE_NOOP("Commands", "Copies the entire right-side file to the left and opens the folder "
                                              "session's next different files."),
                menu, 156),
        command(ids::find, QT_TRANSLATE_NOOP("Commands", "&Find..."),
                QT_TRANSLATE_NOOP("Commands", "Searches for matching text."), menu, 200, keys("Ctrl+F"),
                "command-find"),
        command(ids::findNext, QT_TRANSLATE_NOOP("Commands", "Find N&ext"),
                QT_TRANSLATE_NOOP("Commands", "Finds next occurrence of search string."), menu, 220, keys("F3")),
        command(ids::findPrevious, QT_TRANSLATE_NOOP("Commands", "Find Pre&vious"),
                QT_TRANSLATE_NOOP("Commands", "Finds previous occurrence of search string."), menu, 230,
                keys("Shift+F3")),
    };
}

std::vector<Command> viewMenu()
{
    const char* menu = menus::view;
    return {
        displayFilter(command(ids::showAll, QT_TRANSLATE_NOOP("Commands", "Show &All"),
                              QT_TRANSLATE_NOOP("Commands", "Shows all items, with or without differences."), menu,
                              100, {}, "command-show-all"),
                      QT_TRANSLATE_NOOP("Commands", "All"), 100),
        displayFilter(command(ids::showDifferences, QT_TRANSLATE_NOOP("Commands", "Show &Differences"),
                              QT_TRANSLATE_NOOP("Commands", "Shows only items with differences."), menu, 110, {},
                              "command-show-differences"),
                      QT_TRANSLATE_NOOP("Commands", "Diffs"), 110),
        displayFilter(command(ids::showSame, QT_TRANSLATE_NOOP("Commands", "Show &Same"),
                              QT_TRANSLATE_NOOP("Commands", "Shows only items without differences."), menu, 120, {},
                              "command-show-same"),
                      QT_TRANSLATE_NOOP("Commands", "Same"), 120),
        hidden(toggle(command(ids::showNone, QT_TRANSLATE_NOOP("Commands", "Show N&one"),
                              QT_TRANSLATE_NOOP("Commands", "Hides all items."), menu, 130, {}, "filter-none"))),
        onToolbar(toggle(command(ids::ignoreUnimportant,
                                 QT_TRANSLATE_NOOP("Commands", "Ignore &Unimportant Differences"),
                                 QT_TRANSLATE_NOOP("Commands", "Treats unimportant differences as same."), menu, 210,
                                 {}, "command-ignore-unimportant")),
                  QT_TRANSLATE_NOOP("Commands", "Minor"), 310),
        toggle(command(ids::itemIsImportant, QT_TRANSLATE_NOOP("Commands", "&Item Is Important"),
                       QT_TRANSLATE_NOOP("Commands", "Marks selected item as important or unimportant."), menu, 300)),
        toggle(command(ids::visibleWhitespace, QT_TRANSLATE_NOOP("Commands", "Visible &Whitespace"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides visible spaces, tabs."), menu, 400)),
        hidden(command(ids::displayFont, QT_TRANSLATE_NOOP("Commands", "Display Font..."),
                       QT_TRANSLATE_NOOP("Commands", "Selects the font to use to display file data."), menu, 440, {},
                       "command-font")),
        hidden(command(ids::increaseFont, QT_TRANSLATE_NOOP("Commands", "Increase Display Font Size"),
                       QT_TRANSLATE_NOOP("Commands", "Increases listing font size."), menu, 442)),
        hidden(command(ids::decreaseFont, QT_TRANSLATE_NOOP("Commands", "Decrease Display Font Size"),
                       QT_TRANSLATE_NOOP("Commands", "Decreases listing font size."), menu, 444)),
        hidden(command(ids::resetFont, QT_TRANSLATE_NOOP("Commands", "Reset Display Font Size"),
                       QT_TRANSLATE_NOOP("Commands", "Resets listing font size."), menu, 446)),
        toggle(command(ids::sideBySide, QT_TRANSLATE_NOOP("Commands", "Side-&by-Side Layout"),
                       QT_TRANSLATE_NOOP("Commands", "Arranges panes left and right of each other."), menu, 500, {},
                       "command-side-by-side")),
        toggle(command(ids::overUnder, QT_TRANSLATE_NOOP("Commands", "O&ver-Under Layout"),
                       QT_TRANSLATE_NOOP("Commands", "Arranges panes above and below each other."), menu, 510, {},
                       "command-over-under")),
        toggle(command(ids::textDetails, QT_TRANSLATE_NOOP("Commands", "T&ext Details"),
                       QT_TRANSLATE_NOOP("Commands", "Shows or hides the text details panel at bottom of view."),
                       menu, 520)),
        toggle(command(ids::fileInfo, QT_TRANSLATE_NOOP("Commands", "&File Info"),
                       QT_TRANSLATE_NOOP("Commands",
                                         "Shows or hides file information panels at the top of panes."),
                       menu, 530)),
    };
}

const CommandTableRegistrar sessionRegistrar(sessionMenu());
const CommandTableRegistrar fileRegistrar(fileMenu());
const CommandTableRegistrar editRegistrar(editMenu());
const CommandTableRegistrar searchRegistrar(searchMenu());
const CommandTableRegistrar viewRegistrar(viewMenu());

} // namespace

} // namespace chrono_compare
