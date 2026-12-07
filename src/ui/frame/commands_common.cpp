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

#include "frame/command_ids.h"
#include "frame/command_registry.h"

// --- Version ------------------------------------------------------------
// commands_common.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Help holds three commands: the support page, Keyboard shortcuts and About
// v0.0.13: No Rules button on the toolbar of Folder Sync
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

constexpr const char* loadWorkspace = QT_TRANSLATE_NOOP("Commands", "Load &Workspace");

// The commands that are the same in every view.
// Folder Sync has that button above its preview.
QList<SessionType> typesWithRulesButton()
{
    QList<SessionType> types = newSessionTypes();
    types.removeAll(SessionType::FolderSync);
    return types;
}

std::vector<Command> commonCommands()
{
    return {
        {.id = command_ids::newSession,
         .caption = QT_TRANSLATE_NOOP("Commands", "&New Session"),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens a new view with an empty session of the specified type."),
         .kind = CommandKind::Submenu,
         .menuPath = {menus::session},
         .menuPosition = 100},
        {.id = command_ids::newTab,
         .caption = QT_TRANSLATE_NOOP("Commands", "New &Tab"),
         .description = QT_TRANSLATE_NOOP("Commands",
                                          "Opens a new tab in the current window and displays the Home view."),
         .menuPath = {menus::session},
         .menuPosition = 110,
         .iconName = QStringLiteral("command-new-tab"),
         .shortcuts = {QStringLiteral("Ctrl+T")}},
        {.id = command_ids::newWindow,
         .caption = QT_TRANSLATE_NOOP("Commands", "New W&indow"),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens a new window and displays the Home view."),
         .menuPath = {menus::session},
         .menuPosition = 120,
         .iconName = QStringLiteral("command-new-window")},
        // The Home view has no toolbar.
        {.id = command_ids::openSession,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Open Session"),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens a new view and displays the Home view."),
         .sessionTypes = {SessionType::Home},
         .kind = CommandKind::ActionWithMenu,
         .menuPath = {menus::session},
         .menuPosition = 130,
         .iconName = QStringLiteral("command-sessions"),
         .shortcuts = {QStringLiteral("Ctrl+Shift+O")}},
        {.id = command_ids::openSession,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Open Session"),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens a new view and displays the Home view."),
         .sessionTypes = allTypesButHome(),
         .kind = CommandKind::ActionWithMenu,
         .menuPath = {menus::session},
         .menuPosition = 130,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Sessions"),
         .toolbarPosition = 20,
         .onToolbar = true,
         .iconName = QStringLiteral("command-sessions"),
         .shortcuts = {QStringLiteral("Ctrl+Shift+O")}},
        {.id = command_ids::loadWorkspace,
         .caption = loadWorkspace,
         .description = QT_TRANSLATE_NOOP("Commands", "Lists saved workspaces. Picking one closes any open views and "
                                                      "restores the selected configuration."),
         .kind = CommandKind::Submenu,
         .menuPath = {menus::session},
         .menuPosition = 200},
        {.id = command_ids::manageWorkspaces,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Manage Workspaces..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Lets you rename or delete saved workspaces."),
         .menuPath = {menus::session, loadWorkspace},
         .menuPosition = 9000},
        {.id = command_ids::saveWorkspaceAs,
         .caption = QT_TRANSLATE_NOOP("Commands", "Save Workspace As..."),
         .description = QT_TRANSLATE_NOOP("Commands",
                                          "Saves the current configuration of windows and tabs as a named workspace."),
         .menuPath = {menus::session},
         .menuPosition = 210},
        {.id = command_ids::closeTab,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Close Tab"),
         .description = QT_TRANSLATE_NOOP("Commands", "Closes the current tab."),
         .menuPath = {menus::session},
         .menuPosition = 390,
         .iconName = QStringLiteral("command-close-tab"),
         .shortcuts = {QStringLiteral("Ctrl+W")}},
        {.id = command_ids::exit,
         .caption = QT_TRANSLATE_NOOP("Commands", "E&xit"),
         .description = QT_TRANSLATE_NOOP("Commands", "Quits Chrono Compare, prompting to save any edits. All of the "
                                                      "program's windows will close."),
         .menuPath = {menus::session},
         .menuPosition = 9000,
         .shortcuts = {QStringLiteral("Ctrl+Q")}},

        {.id = command_ids::nextTab,
         .caption = QT_TRANSLATE_NOOP("Commands", "Next Tab"),
         .description = QT_TRANSLATE_NOOP("Commands", "Shows the next tab of the window."),
         .menuPath = {menus::view},
         .menuPosition = 9100,
         .inMenu = false,
         .shortcuts = {QStringLiteral("Ctrl+Tab")}},
        {.id = command_ids::previousTab,
         .caption = QT_TRANSLATE_NOOP("Commands", "Previous Tab"),
         .description = QT_TRANSLATE_NOOP("Commands", "Shows the previous tab of the window."),
         .menuPath = {menus::view},
         .menuPosition = 9110,
         .inMenu = false,
         .shortcuts = {QStringLiteral("Ctrl+Shift+Tab")}},

        {.id = command_ids::options,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Options..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the Options dialog to set program preferences."),
         .menuPath = {menus::tools},
         .menuPosition = 100,
         .iconName = QStringLiteral("command-options")},
        {.id = command_ids::fileFormats,
         .caption = QT_TRANSLATE_NOOP("Commands", "&File Formats..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the File Formats dialog to manage file format settings."),
         .menuPath = {menus::tools},
         .menuPosition = 110,
         .iconName = QStringLiteral("command-file-formats")},
        {.id = command_ids::profiles,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Profiles..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the Profiles dialog to manage profile settings."),
         .menuPath = {menus::tools},
         .menuPosition = 120},
        {.id = command_ids::exportSettings,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Export Settings..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the Export Settings dialog to selectively save settings "
                                                      "and sessions to a file."),
         .menuPath = {menus::tools},
         .menuPosition = 200},
        {.id = command_ids::importSettings,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Import Settings..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the Import Settings dialog to selectively load settings "
                                                      "and sessions from a file."),
         .menuPath = {menus::tools},
         .menuPosition = 210},
        {.id = command_ids::restoreFactoryDefaults,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Restore Factory Defaults..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the Restore Factory Defaults dialog to selectively reset "
                                                      "settings to defaults."),
         .menuPath = {menus::tools},
         .menuPosition = 220},
        {.id = command_ids::saveSnapshot,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Save Snapshot..."),
         .description = QT_TRANSLATE_NOOP("Commands",
                                          "Opens the Save Snapshot dialog to create a snapshot of a folder structure."),
         .menuPath = {menus::tools},
         .menuPosition = 300,
         .iconName = QStringLiteral("command-save-snapshot")},
        {.id = command_ids::editTextFile,
         .caption = QT_TRANSLATE_NOOP("Commands", "Edit &Text File"),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens a new Text Edit view."),
         .menuPath = {menus::tools},
         .menuPosition = 310,
         .iconName = QStringLiteral("session-text-edit")},
        {.id = command_ids::viewPatch,
         .caption = QT_TRANSLATE_NOOP("Commands", "View Pat&ch..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens a new Text Patch view."),
         .menuPath = {menus::tools},
         .menuPosition = 320,
         .iconName = QStringLiteral("session-text-patch")},

        {.id = command_ids::supportPage,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Open the support page"),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the support page of Chrono Compare in your browser."),
         .menuPath = {menus::help},
         .menuPosition = 100,
         .iconName = QStringLiteral("command-help")},
        {.id = command_ids::keyboardShortcuts,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Keyboard shortcuts..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the settings on the keyboard shortcuts."),
         .menuPath = {menus::help},
         .menuPosition = 110},
        {.id = command_ids::about,
         .caption = QT_TRANSLATE_NOOP("Commands", "&About..."),
         .description = QT_TRANSLATE_NOOP("Commands",
                                          "Displays the About window with program version and license information."),
         .menuPath = {menus::help},
         .menuPosition = 120,
         .shortcuts = {QStringLiteral("F1")}},
    };
}

// The commands every session has, but not the Home view.
std::vector<Command> sessionCommands()
{
    return {
        {.id = command_ids::home,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Home"),
         .description = QT_TRANSLATE_NOOP("Commands", "Displays the Home view."),
         .sessionTypes = allTypesButHome(),
         .menuPath = {menus::session},
         .menuPosition = 90,
         .inMenu = false,
         .toolbarPosition = 10,
         .onToolbar = true,
         .iconName = QStringLiteral("command-home")},
        {.id = command_ids::saveSession,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Save Session"),
         .description = QT_TRANSLATE_NOOP("Commands", "Saves the current session."),
         .sessionTypes = newSessionTypes(),
         .menuPath = {menus::session},
         .menuPosition = 300,
         .toolbarPosition = 30,
         .iconName = QStringLiteral("command-save-session"),
         .shortcuts = {QStringLiteral("Ctrl+Shift+S")}},
        {.id = command_ids::saveSessionAs,
         .caption = QT_TRANSLATE_NOOP("Commands", "Save Session &As..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Saves the current session under a new name."),
         .sessionTypes = newSessionTypes(),
         .menuPath = {menus::session},
         .menuPosition = 310,
         .toolbarPosition = 32,
         .iconName = QStringLiteral("command-save-session-as")},
        {.id = command_ids::sessionSettings,
         .caption = QT_TRANSLATE_NOOP("Commands", "Session S&ettings..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the Session Settings dialog."),
         .sessionTypes = typesWithRulesButton(),
         .menuPath = {menus::session},
         .menuPosition = 320,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Rules"),
         .toolbarPosition = 400,
         .onToolbar = true,
         .iconName = QStringLiteral("command-rules")},
        {.id = command_ids::sessionSettings,
         .caption = QT_TRANSLATE_NOOP("Commands", "Session S&ettings..."),
         .description = QT_TRANSLATE_NOOP("Commands", "Opens the Session Settings dialog."),
         .sessionTypes = {SessionType::FolderSync},
         .menuPath = {menus::session},
         .menuPosition = 320,
         .toolbarCaption = QT_TRANSLATE_NOOP("Commands", "Rules"),
         .toolbarPosition = 400,
         .iconName = QStringLiteral("command-rules")},
        {.id = command_ids::sessionLocked,
         .caption = QT_TRANSLATE_NOOP("Commands", "Loc&ked"),
         .description = QT_TRANSLATE_NOOP("Commands", "Locks or unlocks current session."),
         .sessionTypes = newSessionTypes(),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::session},
         .menuPosition = 330,
         .toolbarPosition = 34,
         .iconName = QStringLiteral("command-locked")},
        {.id = command_ids::clearSession,
         .caption = QT_TRANSLATE_NOOP("Commands", "C&lear Session"),
         .description = QT_TRANSLATE_NOOP("Commands", "Replaces the current view with an empty session."),
         .sessionTypes = newSessionTypes(),
         .menuPath = {menus::session},
         .menuPosition = 340,
         .shortcuts = {QStringLiteral("Ctrl+Shift+C")}},
        {.id = command_ids::toolbar,
         .caption = QT_TRANSLATE_NOOP("Commands", "&Toolbar"),
         .description = QT_TRANSLATE_NOOP("Commands", "Shows or hides the toolbar."),
         .sessionTypes = allTypesButHome(),
         .kind = CommandKind::Toggle,
         .menuPath = {menus::view},
         .menuPosition = 990},
    };
}

const CommandTableRegistrar commonRegistrar(commonCommands());
const CommandTableRegistrar sessionRegistrar(sessionCommands());

} // namespace

} // namespace chrono_compare
