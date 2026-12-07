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
#include "picturecompare/picture_command_ids.h"

// --- Version ------------------------------------------------------------
// commands_picture_compare.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

namespace ids = picture_command_ids;

constexpr const char* zoomMenu = QT_TRANSLATE_NOOP("Commands", "&Zoom");

std::vector<Command> forPictureCompare(std::vector<Command> commands)
{
    for (Command& command : commands) {
        command.sessionTypes = {SessionType::PictureCompare};
    }
    return commands;
}

std::vector<Command> sessionMenu()
{
    return {
        {.id = ids::swapSides,
         .caption = QT_TRANSLATE_NOOP("Commands", "S&wap Sides"),
         .description = QT_TRANSLATE_NOOP("Commands", "Exchanges the left and right files."),
         .menuPath = {menus::session},
         .menuPosition = 400,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Swap"),
         .toolbarPosition = 700,
         .onToolbar = true,
         .iconName = QStringLiteral("hex-swap")},
        {.id = ids::reload,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Reload Files"),
         .description = QT_TRANSLATE_NOOP("Commands", "Reloads the displayed files."),
         .menuPath = {menus::session},
         .menuPosition = 410,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Reload"),
         .toolbarPosition = 710,
         .onToolbar = true,
         .iconName = QStringLiteral("hex-reload"),
         .shortcuts = {QStringLiteral("F5")}},
        {.id = ids::recompare,
         .caption = QT_TRANSLATE_NOOP("Commands", "Reco&mpare Files"),
         .description = QT_TRANSLATE_NOOP("Commands", "Recompares the displayed files without reloading."),
         .menuPath = {menus::session},
         .menuPosition = 420,
         .toolbarPosition = 720,
         .iconName = QStringLiteral("hex-recompare"),
         .shortcuts = {QStringLiteral("Ctrl+F5")}},
        {.id = ids::report,
         .caption = QT_TRANSLATE_NOOP("Commands", "Picture Compare Re&port..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Produces the Picture Compare report."),
         .menuPath = {menus::session},
         .menuPosition = 500},
        {.id = ids::info,
         .caption = QT_TRANSLATE_NOOP("Commands", "Picture Compare In&fo"),
         .description = QT_TRANSLATE_NOOP("Commands", "Displays comparison statistics."),
         .menuPath = {menus::session},
         .menuPosition = 510,
         .iconName = QStringLiteral("hex-info"),
         .shortcuts = {QStringLiteral("Ctrl+I")}},
        {.id = ids::compareUsing,
         .caption = QT_TRANSLATE_NOOP("Commands", "Compare Files &Using"),
         .description = QT_TRANSLATE_NOOP(
             "Commands", "Opens the displayed files in a new session using a different class of file view."),
         .kind = CommandKind::Submenu,
         .menuPath = {menus::session},
         .menuPosition = 600},
        {.id = ids::compareParents,
         .caption = QT_TRANSLATE_NOOP("Commands", "Compare Parent Fol&ders"),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens a new Folder Compare session based on the parent folders "
                                                      "of the currently loaded files."),
         .menuPath = {menus::session},
         .menuPosition = 610},
    };
}

std::vector<Command> fileMenu()
{
    return {
        {.id = ids::openFile,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Open File..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens an existing file into the picked pane."),
         .menuPath = {menus::file},
         .menuPosition = 100,
         .toolbarPosition = 40,
         .iconName = QStringLiteral("hex-open"),
         .shortcuts = {QStringLiteral("Ctrl+O")}},
        {.id = ids::openOnFileSystem,
         .caption = QT_TRANSLATE_NOOP("Commands", "Open File on File System..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens an existing local file into the picked pane."),
         .menuPath = {menus::file},
         .menuPosition = 110,
         .inMenu = false,
         .iconName = QStringLiteral("hex-open")},
        {.id = ids::openUsingProfile,
         .caption = QT_TRANSLATE_NOOP("Commands", "Open File Using Profile..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens an existing file into the picked pane using a profile."),
         .menuPath = {menus::file},
         .menuPosition = 120,
         .inMenu = false},
        {.id = ids::openClipboard,
         .caption = QT_TRANSLATE_NOOP("Commands", "Open &Clipboard"),
         .description = QT_TRANSLATE_NOOP("Commands", "Loads the Clipboard contents into the picked pane."),
         .menuPath = {menus::file},
         .menuPosition = 130,
         .shortcuts = {QStringLiteral("Ctrl+Shift+V")}},
        {.id = ids::openWith,
         .caption = QT_TRANSLATE_NOOP("Commands", "Open &With"),
         .description = QT_TRANSLATE_NOOP(
             "Commands", "Opens the picked pane's file in one of the external Open With applications."),
         .kind = CommandKind::Submenu,
         .menuPath = {menus::file},
         .menuPosition = 140},
    };
}

std::vector<Command> editMenu()
{
    return {
        {.id = ids::copy,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Copy"),
         .description = QT_TRANSLATE_NOOP("Commands", "Copies the selection to the Clipboard."),
         .menuPath = {menus::edit},
         .menuPosition = 100,
         .iconName = QStringLiteral("hex-copy"),
         .shortcuts = {QStringLiteral("Ctrl+C")}},
    };
}

std::vector<Command> searchMenu()
{
    return {
        {.id = ids::nextDifferenceFiles,
         .caption = QT_TRANSLATE_NOOP("Commands", "Ne&xt Difference Files"),
         .description = QT_TRANSLATE_NOOP(
             "Commands", "Opens the parent folder session's next pair of files with differences."),
         .menuPath = {menus::search},
         .menuPosition = 150},
        {.id = ids::previousDifferenceFiles,
         .caption = QT_TRANSLATE_NOOP("Commands", "Previo&us Difference Files"),
         .description = QT_TRANSLATE_NOOP(
             "Commands", "Opens the parent folder session's previous pair of files with differences."),
         .menuPath = {menus::search},
         .menuPosition = 152},
        {.id = ids::copyRightOpenNext,
         .caption = QT_TRANSLATE_NOOP("Commands", "Copy File to Right and Open Next Difference"),
         .description = QT_TRANSLATE_NOOP("Commands", "Copies the entire left-side file to the right and opens the "
                                                      "folder session's next different files."),
         .menuPath = {menus::search},
         .menuPosition = 154},
        {.id = ids::copyLeftOpenNext,
         .caption = QT_TRANSLATE_NOOP("Commands", "Copy File to Left and Open Next Difference"),
         .description = QT_TRANSLATE_NOOP("Commands", "Copies the entire right-side file to the left and opens the "
                                                      "folder session's next different files."),
         .menuPath = {menus::search},
         .menuPosition = 156},
    };
}

std::vector<Command> differenceMenu()
{
    return {
        {.id = ids::toleranceMode,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Tolerance Mode"),
         .description = QT_TRANSLATE_NOOP("Commands", "Detects pixel differences greater than configurable tolerance."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 100,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Tol"),
         .toolbarPosition = 100,
         .onToolbar = true,
         .iconName = QStringLiteral("picture-tolerance")},
        {.id = ids::rangeMode,
         .caption = QT_TRANSLATE_NOOP("Commands", "Mismatch &Range Mode"),
         .description = QT_TRANSLATE_NOOP("Commands", "Measures degree of pixel difference."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 110,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Range"),
         .toolbarPosition = 110,
         .onToolbar = true,
         .iconName = QStringLiteral("picture-range")},
        {.id = ids::blendMode,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Blend Mode"),
         .description = QT_TRANSLATE_NOOP("Commands", "Blends pictures based on configurable percentage."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 120,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Blend"),
         .toolbarPosition = 120,
         .onToolbar = true,
         .iconName = QStringLiteral("picture-blend")},
        {.id = ids::ignoreUnimportant,
         .caption = QT_TRANSLATE_NOOP("Commands", "Ignore &Unimportant Differences"),
         .description = QT_TRANSLATE_NOOP("Commands", "Treats unimportant differences as same."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 200,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Minor"),
         .toolbarPosition = 310,
         .onToolbar = true,
         .iconName = QStringLiteral("command-ignore-unimportant")},
        {.id = ids::autoScale,
         .caption = QT_TRANSLATE_NOOP("Commands", "Auto &Scale"),
         .description = QT_TRANSLATE_NOOP("Commands", "Forces pictures to have same height or width."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 300,
         .toolbarPosition = 320,
         .iconName = QStringLiteral("picture-auto-scale")},
        {.id = ids::rotateRight,
         .caption = QT_TRANSLATE_NOOP("Commands", "Rotate &Clockwise"),
         .description = QT_TRANSLATE_NOOP("Commands", "Spins current picture to right by 90 degrees."),
         .menuPath = {menus::view},
         .menuPosition = 310,
         .toolbarPosition = 330,
         .iconName = QStringLiteral("picture-rotate-right")},
        {.id = ids::rotateLeft,
         .caption = QT_TRANSLATE_NOOP("Commands", "Rotate C&ounterclockwise"),
         .description = QT_TRANSLATE_NOOP("Commands", "Spins current picture to left by 90 degrees."),
         .menuPath = {menus::view},
         .menuPosition = 320,
         .toolbarPosition = 332,
         .iconName = QStringLiteral("picture-rotate-left")},
        {.id = ids::flipHorizontally,
         .caption = QT_TRANSLATE_NOOP("Commands", "Flip &Horizontally"),
         .description =
             QT_TRANSLATE_NOOP("Commands", "Swaps pixels of current picture relative to its horizontal center."),
         .menuPath = {menus::view},
         .menuPosition = 330,
         .toolbarPosition = 334,
         .iconName = QStringLiteral("picture-flip-horizontal")},
        {.id = ids::flipVertically,
         .caption = QT_TRANSLATE_NOOP("Commands", "Flip &Vertically"),
         .description =
             QT_TRANSLATE_NOOP("Commands", "Swaps pixels of current picture relative to its vertical center."),
         .menuPath = {menus::view},
         .menuPosition = 340,
         .toolbarPosition = 336,
         .iconName = QStringLiteral("picture-flip-vertical")},
        {.id = ids::resetOffset,
         .caption = QT_TRANSLATE_NOOP("Commands", "Reset &Difference Offset"),
         .description = QT_TRANSLATE_NOOP("Commands", "Realigns top left corner of both pictures."),
         .menuPath = {menus::view},
         .menuPosition = 350},
    };
}

std::vector<Command> displayMenu()
{
    return {
        {.id = ids::compareMetadata,
         .caption = QT_TRANSLATE_NOOP("Commands", "Compare &Metadata"),
         .description = QT_TRANSLATE_NOOP("Commands", "Compares or ignores metadata."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 400,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Meta"),
         .toolbarPosition = 800,
         .onToolbar = true,
         .iconName = QStringLiteral("picture-metadata")},
        {.id = ids::visibleWhitespace,
         .caption = QT_TRANSLATE_NOOP("Commands", "Visible &Whitespace"),
         .description = QT_TRANSLATE_NOOP("Commands", "Shows or hides visible spaces, tabs."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 410},
        {.id = ids::displayFont,
         .caption = QT_TRANSLATE_NOOP("Commands", "Display Font..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Selects the font to use to display file data."),
         .menuPath = {menus::view},
         .menuPosition = 420,
         .inMenu = false},
        {.id = ids::increaseFont,
         .caption = QT_TRANSLATE_NOOP("Commands", "Increase Display Font Size"),
         .description = QT_TRANSLATE_NOOP("Commands", "Increases listing font size."),
         .menuPath = {menus::view},
         .menuPosition = 430,
         .inMenu = false},
        {.id = ids::decreaseFont,
         .caption = QT_TRANSLATE_NOOP("Commands", "Decrease Display Font Size"),
         .description = QT_TRANSLATE_NOOP("Commands", "Decreases listing font size."),
         .menuPath = {menus::view},
         .menuPosition = 440,
         .inMenu = false},
        {.id = ids::resetFont,
         .caption = QT_TRANSLATE_NOOP("Commands", "Reset Display Font Size"),
         .description = QT_TRANSLATE_NOOP("Commands", "Resets listing font size."),
         .menuPath = {menus::view},
         .menuPosition = 450,
         .inMenu = false},
        {.id = ids::blendToggle,
         .caption = QT_TRANSLATE_NOOP("Commands", "Bl&end Toggle"),
         .description = QT_TRANSLATE_NOOP("Commands", "Switches between left and right pictures."),
         .menuPath = {menus::view},
         .menuPosition = 500,
         .toolbarPosition = 130,
         .iconName = QStringLiteral("picture-blend-toggle")},
        {.id = ids::fileInfo,
         .caption = QT_TRANSLATE_NOOP("Commands", "&File Info"),
         .description = QT_TRANSLATE_NOOP("Commands",
                                          "Shows or hides file information panels at the top of panes."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 900},
        {.id = ids::fullScreen,
         .caption = QT_TRANSLATE_NOOP("Commands", "Fu&ll Screen"),
         .description = QT_TRANSLATE_NOOP(
             "Commands", "Displays the picked pane full screen. Press ESC to exit full screen mode."),
         .menuPath = {menus::view},
         .menuPosition = 910,
         .toolbarPosition = 820,
         .iconName = QStringLiteral("picture-full-screen"),
         .shortcuts = {QStringLiteral("F11")}},
        {.id = ids::zoomIn,
         .caption = QT_TRANSLATE_NOOP("Commands", "Zoom &In"),
         .description = QT_TRANSLATE_NOOP("Commands", "Makes pictures appear to be larger."),
         .menuPath = {menus::view, zoomMenu},
         .menuPosition = 920,
         .toolbarPosition = 830,
         .iconName = QStringLiteral("picture-zoom-in"),
         .shortcuts = {QStringLiteral("Ctrl++"), QStringLiteral("Ctrl+=")}},
        {.id = ids::zoomOut,
         .caption = QT_TRANSLATE_NOOP("Commands", "Zoom &Out"),
         .description = QT_TRANSLATE_NOOP("Commands", "Makes pictures appear to be smaller."),
         .menuPath = {menus::view, zoomMenu},
         .menuPosition = 921,
         .toolbarPosition = 832,
         .iconName = QStringLiteral("picture-zoom-out"),
         .shortcuts = {QStringLiteral("Ctrl+-")}},
        {.id = ids::actualSize,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Actual Size"),
         .description = QT_TRANSLATE_NOOP("Commands", "Makes pictures appear at actual size."),
         .menuPath = {menus::view, zoomMenu},
         .menuPosition = 922,
         .toolbarPosition = 834,
         .iconName = QStringLiteral("picture-zoom-actual")},
        {.id = ids::fitToWindow,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Fit to Window"),
         .description = QT_TRANSLATE_NOOP("Commands", "Makes pictures appear to fill panes."),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view, zoomMenu},
         .menuPosition = 923,
         .toolbarPosition = 836,
         .iconName = QStringLiteral("picture-zoom-fit")},
        {.id = ids::format,
         .caption = QT_TRANSLATE_NOOP("Commands", "Format"),
         .description = QT_TRANSLATE_NOOP("Commands", "Picks the file format the files are read with."),
         .kind = CommandKind::ActionWithMenu,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Format"),
         .toolbarPosition = 410,
         .onToolbar = true,
         .iconName = QStringLiteral("command-file-formats")},
    };
}

const CommandTableRegistrar sessionRegistrar(forPictureCompare(sessionMenu()));
const CommandTableRegistrar fileRegistrar(forPictureCompare(fileMenu()));
const CommandTableRegistrar editRegistrar(forPictureCompare(editMenu()));
const CommandTableRegistrar searchRegistrar(forPictureCompare(searchMenu()));
const CommandTableRegistrar differenceRegistrar(forPictureCompare(differenceMenu()));
const CommandTableRegistrar displayRegistrar(forPictureCompare(displayMenu()));

} // namespace

} // namespace chrono_compare
