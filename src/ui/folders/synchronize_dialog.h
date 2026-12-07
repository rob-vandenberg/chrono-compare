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

#include "foldersync/sync_plan.h"
#include "operations/operation_dialog.h"

// --- Version ------------------------------------------------------------
// synchronize_dialog.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

// What a synchronization is going to do, line by line; nothing that does not apply.
QStringList syncTotalsTexts(const foldersync::SyncTotals& totals);

// Asks whether a synchronization is to be done.
class SynchronizeDialog : public operations::OperationDialog
{
    Q_OBJECT

public:
    SynchronizeDialog(const QString& title, const foldersync::SyncTotals& totals, QWidget* parent = nullptr);
};

} // namespace chrono_compare
