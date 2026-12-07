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

#include "textcompare/text_compare_command_ids.h"

// --- Version ------------------------------------------------------------
// table_command_ids.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

// Table Compare has the commands of Text Compare that fit, and these.
namespace chrono_compare::table_command_ids {

inline const QString openOnFileSystem = QStringLiteral("file.open-on-file-system");
inline const QString openUsingProfile = QStringLiteral("file.open-using-profile");
inline const QString saveOnFileSystemAs = QStringLiteral("file.save-on-file-system-as");
inline const QString saveUsingProfileAs = QStringLiteral("file.save-using-profile-as");

inline const QString copyCellToSide = QStringLiteral("edit.copy-cell-to-other-side");
inline const QString copyCellToLeft = QStringLiteral("edit.copy-cell-to-left");
inline const QString copyCellToRight = QStringLiteral("edit.copy-cell-to-right");
inline const QString deleteRow = QStringLiteral("edit.delete-row");
inline const QString deleteColumn = QStringLiteral("edit.delete-column");
inline const QString insertRowBefore = QStringLiteral("edit.insert-row-before");
inline const QString insertRowAfter = QStringLiteral("edit.insert-row-after");
inline const QString insertColumnBefore = QStringLiteral("edit.insert-column-before");
inline const QString insertColumnAfter = QStringLiteral("edit.insert-column-after");
inline const QString modify = QStringLiteral("edit.modify");
inline const QString sort = QStringLiteral("edit.sort");

inline const QString nextCell = QStringLiteral("search.next-difference-cell");
inline const QString previousCell = QStringLiteral("search.previous-difference-cell");
inline const QString nextRow = QStringLiteral("search.next-difference-row");
inline const QString previousRow = QStringLiteral("search.previous-difference-row");
inline const QString nextSheet = QStringLiteral("search.next-difference-sheet");
inline const QString previousSheet = QStringLiteral("search.previous-difference-sheet");

inline const QString hideSameColumns = QStringLiteral("view.hide-same-columns");
inline const QString resizeColumns = QStringLiteral("view.resize-columns-to-fit");
inline const QString rowNumbers = QStringLiteral("view.row-numbers");

} // namespace chrono_compare::table_command_ids
