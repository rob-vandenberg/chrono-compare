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

#include "frame/command_settings.h"
#include "frame/command_target.h"

#include <QHash>
#include <QObject>

// --- Version ------------------------------------------------------------
// command_bars.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

class QAction;
class QMainWindow;
class QMenu;
class QToolBar;

namespace chrono_compare {

// Builds one window's menu bar, toolbar and shortcuts from the commands of the
// current view, and keeps their state.
class CommandBars : public QObject
{
    Q_OBJECT

public:
    CommandBars(QMainWindow& window, CommandTarget& target, const CommandRegistry& registry, CommandSettings& settings);

    void build(SessionType type);
    void updateStates();

    QAction* action(const QString& id) const { return m_actions.value(id); }
    QToolBar* toolbar() const { return m_toolbar; }

private:
    void removeAll();
    void createActions();
    void buildMenus();
    void buildToolbar();
    QMenu* menuAt(const std::vector<const char*>& path, int position);
    void separate(QMenu* menu, int position);
    QMenu* createCommandMenu(const Command& command, QWidget* parent);
    void addToolbarCommand(const Command& command);
    void showToolbarMenu(const QPoint& position);

    QMainWindow& m_window;
    CommandTarget& m_target;
    const CommandRegistry& m_registry;
    CommandSettings& m_settings;
    QToolBar* m_toolbar;
    SessionType m_type = SessionType::Home;
    QList<const Command*> m_commands;
    QHash<QString, QAction*> m_actions;
    QHash<QString, QMenu*> m_menus; // by path, untranslated
    QHash<QMenu*, int> m_groups;    // the hundreds of the last item placed
    QList<QMenu*> m_toolbarMenus;
};

} // namespace chrono_compare
