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

#include "operations/operation_builders.h"
#include "operations/operation_dialog.h"

class QButtonGroup;
class QComboBox;

// --- Version ------------------------------------------------------------
// folder_target_dialog.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// Copy to Folder and Move to Folder.
class FolderTargetDialog : public OperationDialog
{
    Q_OBJECT

public:
    struct Setup
    {
        bool moves = false;
        SelectionSummary selection;
        QString baseFolder; // a relative target is below it
        QStringList recentFolders;
        FolderStructure structure = FolderStructure::KeepRelative;
        bool includeHidden = false;
    };

    explicit FolderTargetDialog(const Setup& setup, QWidget* parent = nullptr);

    QString folder() const;
    FolderStructure structure() const;
    bool includeHidden() const;

private:
    void browse();

    QString m_baseFolder;
    QComboBox* m_folder;
    QButtonGroup* m_structure;
    QCheckBox* m_includeHidden;
};

} // namespace chrono_compare::operations
