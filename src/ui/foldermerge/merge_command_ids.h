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

#include <QString>

// --- Version ------------------------------------------------------------
// merge_command_ids.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare::merge_command_ids {

// The commands of Folder Merge alone; the others are those of the folder views.
inline const QString merge = QStringLiteral("folder-merge.merge");
inline const QString copyToOutput = QStringLiteral("folder-merge.copy-to-output");
inline const QString show = QStringLiteral("folder-merge.show-%1"); // the display filters, by number
inline const QString changes = QStringLiteral("folder-merge.changes"); // the toolbar's button with the filters
inline const QString ignoreSameChanges = QStringLiteral("folder-merge.ignore-same-changes");
inline const QString centerPane = QStringLiteral("folder-merge.center-pane");
inline const QString browseCenter = QStringLiteral("folder-merge.browse-center");
inline const QString browseOutput = QStringLiteral("folder-merge.browse-output");
inline const QString upCenter = QStringLiteral("folder-merge.up-center");
inline const QString upOutput = QStringLiteral("folder-merge.up-output");
inline const QString compareLeft = QStringLiteral("folder-merge.compare-left-to-output");
inline const QString compareCenter = QStringLiteral("folder-merge.compare-center-to-output");
inline const QString compareRight = QStringLiteral("folder-merge.compare-right-to-output");
inline const QString mergeParents = QStringLiteral("folder-merge.merge-parent-folders");

} // namespace chrono_compare::merge_command_ids
