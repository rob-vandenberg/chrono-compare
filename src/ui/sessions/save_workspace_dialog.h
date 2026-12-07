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
// save_workspace_dialog.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QComboBox;

namespace chrono_compare {

class WorkspaceStore;

// Asks the name a workspace is saved under.
class SaveWorkspaceDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SaveWorkspaceDialog(const WorkspaceStore& store, QWidget* parent = nullptr);

    QString name() const;
    void accept() override;

private:
    const WorkspaceStore& m_store;
    QComboBox* m_name;
};

} // namespace chrono_compare
