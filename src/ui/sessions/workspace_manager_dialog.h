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

#include <QDialog>

// --- Version ------------------------------------------------------------
// workspace_manager_dialog.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QComboBox;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSettings;

namespace chrono_compare {

class CommandSettings;
class ShortcutEdit;
class WorkspaceStore;

// Renames and deletes workspaces and gives them shortcuts; says which one is
// loaded at start and saved at exit. Everything is done at once.
class WorkspaceManagerDialog : public QDialog
{
    Q_OBJECT

public:
    WorkspaceManagerDialog(WorkspaceStore& store, QSettings& settings, const CommandSettings& commands,
                           QWidget* parent = nullptr);

    QListWidget* list() const { return m_list; }
    void removeCurrent();

private:
    QString currentName() const;
    void fill();
    void showCurrent();
    void renameItem(QListWidgetItem* item);
    void takeShortcut(const QString& shortcut);
    void keepStartup();

    WorkspaceStore& m_store;
    QSettings& m_settings;
    const CommandSettings& m_commands;
    QListWidget* m_list;
    ShortcutEdit* m_shortcut;
    QPushButton* m_removeShortcut;
    QLabel* m_message;
    QComboBox* m_load;
    QComboBox* m_save;
    QPushButton* m_rename;
    QPushButton* m_delete;
};

} // namespace chrono_compare
