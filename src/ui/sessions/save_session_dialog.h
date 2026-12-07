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
// save_session_dialog.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace chrono_compare {

class SessionStore;

// Asks the name and the folder a session is saved under.
class SaveSessionDialog : public QDialog
{
    Q_OBJECT

public:
    SaveSessionDialog(SessionStore& store, const QString& name, const QString& currentId, QWidget* parent = nullptr);

    QString name() const;
    QString folderId() const;
    // The session of that name in that folder; empty: none.
    QString existingId() const;

    void accept() override;

private:
    void fill();
    void addFolders(QTreeWidgetItem* parent, const QString& parentId);
    void addFolder();

    SessionStore& m_store;
    QString m_folderId;
    QLineEdit* m_name;
    QTreeWidget* m_folders;
    QPushButton* m_ok;
};

} // namespace chrono_compare
