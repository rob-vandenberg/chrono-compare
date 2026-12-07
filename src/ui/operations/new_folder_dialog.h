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

#include "operations/operation_dialog.h"

class QLineEdit;

// --- Version ------------------------------------------------------------
// new_folder_dialog.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

class NewFolderDialog : public OperationDialog
{
    Q_OBJECT

public:
    // The folders in which it is made: one, or one on each side.
    explicit NewFolderDialog(const QStringList& parentFolders, QWidget* parent = nullptr);

    // One path for each parent folder.
    QStringList paths() const;

private:
    QStringList m_parentFolders;
    QLineEdit* m_name;
};

} // namespace chrono_compare::operations
