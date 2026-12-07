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

#include "folders/folder_entry.h"
#include "operations/operation_dialog.h"

#include <optional>

class QButtonGroup;

// --- Version ------------------------------------------------------------
// side_operation_dialog.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

enum class SideOperation { Copy, Move, Exchange, Merge, CopyToOutput };

// Copy and Move to a side, and the confirmations of Exchange, Merge and Copy to Output.
class SideOperationDialog : public OperationDialog
{
    Q_OBJECT

public:
    struct Setup
    {
        SideOperation operation = SideOperation::Copy;
        SelectionSummary selection;
        QString leftFolder;
        QString rightFolder;
        QString outputFolder; // Merge and Copy to Output
        // Copy and Move: where it goes when that is clear; otherwise the dialog asks.
        std::optional<folders::Side> toSide;
        bool includeHidden = false;
    };

    explicit SideOperationDialog(const Setup& setup, QWidget* parent = nullptr);

    // Copy and Move: the side it goes to.
    folders::Side targetSide() const;
    bool includeHidden() const;

private:
    QButtonGroup* m_sides = nullptr;
    QCheckBox* m_includeHidden;
    folders::Side m_fixedSide = folders::Side::Right;
};

} // namespace chrono_compare::operations
