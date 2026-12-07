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

#include "foldermerge/merge_plan.h"
#include "operations/operation_dialog.h"

// --- Version ------------------------------------------------------------
// merge_dialog.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

// What a merge is going to do, line by line; nothing that does not apply.
QStringList mergeTotalsTexts(const foldermerge::MergeTotals& totals);

// Asks whether a merge, or a copy to the output, is to be done.
class MergeDialog : public operations::OperationDialog
{
    Q_OBJECT

public:
    MergeDialog(const QString& title, const foldermerge::MergeTotals& totals, const QString& output,
                QWidget* parent = nullptr);
};

} // namespace chrono_compare
