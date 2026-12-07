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

// --- Version ------------------------------------------------------------
// delete_dialog.h 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: A warning when folders on an FTP server are deleted
// v0.0.7: Initial release

class QLabel;

namespace chrono_compare::operations {

class DeleteDialog : public OperationDialog
{
    Q_OBJECT

public:
    struct Setup
    {
        SelectionSummary selection;
        qsizetype leftItems = 0; // how many of the selected items each side has
        qsizetype rightItems = 0;
        qsizetype leftFolders = 0; // how many of those are folders
        qsizetype rightFolders = 0;
        QString leftFolder;
        QString rightFolder;
        bool requireSide = false; // no side is chosen beforehand when both have items
        bool useTrash = true;
        bool includeHidden = false;
    };

    explicit DeleteDialog(const Setup& setup, QWidget* parent = nullptr);

    bool left() const;
    bool right() const;
    bool useTrash() const;
    bool includeHidden() const;

private:
    QCheckBox* m_left;
    QCheckBox* m_right;
    QCheckBox* m_useTrash;
    QCheckBox* m_includeHidden;
    QLabel* m_ftpLinks;
};

} // namespace chrono_compare::operations
