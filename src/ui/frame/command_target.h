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

#include <QString>

#include <optional>

// --- Version ------------------------------------------------------------
// command_target.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

class QMenu;
class QWidget;

namespace chrono_compare {

// How a command stands now. An empty caption or icon is the command's own.
struct CommandState
{
    bool enabled = true;
    bool checked = false;
    bool visible = true;
    QString caption{};
    QString iconName{};
};

// What carries commands out: the current view, then its window.
class CommandTarget
{
public:
    virtual ~CommandTarget() = default;

    // Nothing: this target does not know the command. A command no target knows is shown disabled.
    virtual std::optional<CommandState> commandState(const QString& id) const = 0;
    // False: not a command of this target.
    virtual bool runCommand(const QString& id, bool checked) = 0;
    // Adds the items of a command with a menu; called each time the menu opens.
    virtual void fillCommandMenu(const QString& id, QMenu& menu) = 0;
    // The widget of a toolbar widget command, or none.
    virtual QWidget* createToolbarWidget(const QString& id, QWidget* parent) = 0;
};

} // namespace chrono_compare
