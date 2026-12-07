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

#include "folders/folder_view.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// folder_info_dialog.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Notes below the numbers
// v0.0.10: Initial release

namespace chrono_compare {

// The statistics of a Folder Compare.
class FolderInfoDialog : public QDialog
{
    Q_OBJECT

public:
    FolderInfoDialog(const folders::FolderStatistics& statistics, const QString& left, const QString& right,
                     QWidget* parent = nullptr);
    void addNotes(const QStringList& notes);
};

} // namespace chrono_compare
