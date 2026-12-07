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

#include "folders/folder_row_model.h"

#include <QHash>
#include <QSet>
#include <QWidget>

// --- Version ------------------------------------------------------------
// folder_contents.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Says when reading was stopped
// v0.0.13: Initial release

namespace chrono_compare {

// The lines of a comparison with these names, as they are now.
QHash<FolderRowKey, const folders::FolderNode*> findFolderNodes(const folders::FolderComparison& comparison,
                                                                const QSet<FolderRowKey>& keys);

// The line of a path on one side; null: there is none, or it is not known yet. The nearest folder above it that is
// known is given too, if it is asked for.
const folders::FolderNode* findFolderNode(const folders::FolderComparison& comparison, folders::Side side,
                                          const QString& relativePath,
                                          const folders::FolderNode** nearestFolder = nullptr);

enum class FoldersRead {
    Whole,
    Cancelled, // the person gave up, or the comparison or the window is gone
    Stopped,   // reading ended before all was read
};

// Waits until all the folders of these names are read, with all that is in them; shows that it waits.
FoldersRead readFoldersWhole(folders::FolderComparison* comparison, const QSet<FolderRowKey>& keys, QWidget* parent);

} // namespace chrono_compare
