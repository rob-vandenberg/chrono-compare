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

#include <QList>

#include <array>

// --- Version ------------------------------------------------------------
// attributes_dialog.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// The access permissions of the selected items.
class AttributesDialog : public OperationDialog
{
    Q_OBJECT

public:
    // modes: of the selected items, as the comparison knows them.
    AttributesDialog(const SelectionSummary& selection, const QList<quint32>& modes, QWidget* parent = nullptr);

    quint32 permissionsToSet() const;
    quint32 permissionsToClear() const;

private:
    quint32 boxesIn(Qt::CheckState state) const;

    std::array<QCheckBox*, 9> m_boxes{}; // of the bits 8 to 0
};

} // namespace chrono_compare::operations
