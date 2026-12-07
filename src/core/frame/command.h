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

#pragma once

#include "frame/session_type.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <vector>

// --- Version ------------------------------------------------------------
// command.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: A toggle with a menu
// v0.0.5: Initial release

namespace chrono_compare {

enum class CommandKind {
    Action,          // does something
    Toggle,          // is on or off
    Submenu,         // a submenu the view or the window fills; does nothing itself
    ActionWithMenu,  // an action in the menu; on the toolbar a button with a dropdown
    ToggleWithMenu,  // an action with a menu that is also on or off
    ToolbarWidget,   // a widget the view makes, on the toolbar only (a filter edit)
};

// The ways the display filters are laid out on the toolbar.
enum class DisplayFilterMode { DropDown, Favorites, Toggles };

// The menus of the menu bar, untranslated; a command's menu path starts with one.
namespace menus {
inline constexpr const char* session = QT_TRANSLATE_NOOP("Commands", "&Session");
inline constexpr const char* file = QT_TRANSLATE_NOOP("Commands", "&File");
inline constexpr const char* actions = QT_TRANSLATE_NOOP("Commands", "&Actions");
inline constexpr const char* edit = QT_TRANSLATE_NOOP("Commands", "&Edit");
inline constexpr const char* search = QT_TRANSLATE_NOOP("Commands", "Sea&rch");
inline constexpr const char* view = QT_TRANSLATE_NOOP("Commands", "&View");
inline constexpr const char* tools = QT_TRANSLATE_NOOP("Commands", "&Tools");
inline constexpr const char* help = QT_TRANSLATE_NOOP("Commands", "&Help");
} // namespace menus

// One command, as data. The texts are written with QT_TRANSLATE_NOOP in the
// context "Commands" and translated when shown, so a table can be static.
struct Command
{
    QString id{};                          // "session.new-tab"; the same id may be in several tables for other types
    const char* caption = "";            // menu text, with its & letter
    const char* description = "";
    QList<SessionType> sessionTypes{};     // the views it belongs to; empty: all
    CommandKind kind = CommandKind::Action;

    // The menu: the path from the menu bar, e.g. {menus::view, "Columns"}; empty: never in a menu. Commands are
    // sorted by position; a separator stands between positions of different hundreds. A submenu that
    // is only a path stands where the lowest position in it is.
    std::vector<const char*> menuPath{};
    int menuPosition = 0;
    bool inMenu = true;                  // shown there by default

    // The toolbar, sorted and separated in the same way.
    const char* toolbarCaption = "";     // the short text below the icon; empty: the caption
    int toolbarPosition = 0;             // 0: never on the toolbar
    bool onToolbar = false;              // shown there by default
    QList<DisplayFilterMode> displayFilterModes{}; // a display filter: on the toolbar in these layouts instead

    QString iconName{};                    // a file of art/icons-light/ and art/icons-dark/, without its ending
    QStringList shortcuts{};               // in Qt's portable text, "Ctrl+T"

    bool belongsTo(SessionType type) const { return sessionTypes.isEmpty() || sessionTypes.contains(type); }
    bool isDisplayFilter() const { return !displayFilterModes.isEmpty(); }
};

// The translated texts; plain is without the & letter.
QString commandText(const char* text);
QString commandPlainCaption(const Command& command);
QString commandToolbarCaption(const Command& command);

// Every type but Home.
QList<SessionType> allTypesButHome();

} // namespace chrono_compare
