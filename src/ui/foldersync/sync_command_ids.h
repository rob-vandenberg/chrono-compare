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
// sync_command_ids.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare::sync_command_ids {

// The commands of Folder Sync alone; the others are those of the folder views.
inline const QString leaveAlone = QStringLiteral("folder-sync.leave-alone");
inline const QString copyRightToLeft = QStringLiteral("folder-sync.copy-right-to-left");
inline const QString copyLeftToRight = QStringLiteral("folder-sync.copy-left-to-right");
inline const QString deleteLeft = QStringLiteral("folder-sync.delete-left");
inline const QString deleteRight = QStringLiteral("folder-sync.delete-right");
inline const QString runSync = QStringLiteral("folder-sync.run");
inline const QString compareBaseFolders = QStringLiteral("folder-sync.compare-base-folders");
inline const QString nextConflict = QStringLiteral("folder-sync.next-conflict");
inline const QString previousConflict = QStringLiteral("folder-sync.previous-conflict");

} // namespace chrono_compare::sync_command_ids
