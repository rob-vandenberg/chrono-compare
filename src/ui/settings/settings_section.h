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

#include <QWidget>

#include <functional>

// --- Version ------------------------------------------------------------
// settings_section.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QLabel;
class QVBoxLayout;

namespace chrono_compare {

class Appearance;
class FileSessionStore;
class WindowManager;
class WorkspaceStore;

// What the sections of the settings window work on.
struct SettingsContext
{
    WindowManager& windows; // has the QSettings, the tab options and the command settings
    Appearance& appearance;
    FileSessionStore& sessions;
    WorkspaceStore& workspaces;
};

// The content of one section of the settings window. Its constructor builds
// the fields; nothing is kept before apply().
class SettingsSection : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsSection(QWidget* parent = nullptr);

    // Shows the settings as they are.
    virtual void load() = 0;
    // OK was pressed.
    virtual void apply() = 0;
    // Shows the standard settings; apply() keeps them.
    virtual void showDefaults() = 0;
    // Cancel: takes back what was already shown outside the window.
    virtual void revert() {}

protected:
    // The rows stand under each other in it, with the room below them.
    QVBoxLayout* rows() const { return m_rows; }
    QLabel* addHeading(const QString& text);
    void addSeparator();
    // The rows take all of the height; one of them must be able to grow.
    void fillHeight();
    // Indented under the row before it.
    void addIndented(QWidget* widget);

private:
    QVBoxLayout* m_rows;
};

} // namespace chrono_compare
