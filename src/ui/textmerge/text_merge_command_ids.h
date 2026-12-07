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
// text_merge_command_ids.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

// The ids of the commands only the Text Merge view has.
namespace chrono_compare::merge_command_ids {

inline const QString compareToOutput = QStringLiteral("session.compare-to-output");
inline const QString mergeParents = QStringLiteral("session.merge-parent-folders");

inline const QString conflict = QStringLiteral("edit.conflict");
inline const QString takeLeft = QStringLiteral("edit.take-left");
inline const QString takeCenter = QStringLiteral("edit.take-center");
inline const QString takeRight = QStringLiteral("edit.take-right");
inline const QString takeLeftRight = QStringLiteral("edit.take-left-then-right");
inline const QString takeRightLeft = QStringLiteral("edit.take-right-then-left");
inline const QString takeLeftLine = QStringLiteral("edit.take-left-line");
inline const QString takeCenterLine = QStringLiteral("edit.take-center-line");
inline const QString takeRightLine = QStringLiteral("edit.take-right-line");

inline const QString clearConflictNext = QStringLiteral("search.clear-conflict-section-next");
inline const QString nextConflict = QStringLiteral("search.next-conflict-section");
inline const QString previousConflict = QStringLiteral("search.previous-conflict-section");
inline const QString takeLeftFileNext = QStringLiteral("search.take-left-file-and-next");
inline const QString takeRightFileNext = QStringLiteral("search.take-right-file-and-next");
inline const QString nextLeftTaken = QStringLiteral("search.next-left-taken");
inline const QString previousLeftTaken = QStringLiteral("search.previous-left-taken");
inline const QString nextRightTaken = QStringLiteral("search.next-right-taken");
inline const QString previousRightTaken = QStringLiteral("search.previous-right-taken");

inline const QString showChanges = QStringLiteral("view.show-changes");
inline const QString showConflicts = QStringLiteral("view.show-conflicts");
inline const QString showLeftChanges = QStringLiteral("view.show-left-changes");
inline const QString showRightChanges = QStringLiteral("view.show-right-changes");
inline const QString showMergeable = QStringLiteral("view.show-mergeable");
inline const QString showUnchanged = QStringLiteral("view.show-unchanged");
inline const QString diffs = QStringLiteral("view.changes-filter"); // the toolbar's, with a menu
inline const QString ignoreSame = QStringLiteral("view.ignore-same-changes");
inline const QString favorLeft = QStringLiteral("view.favor-left-changes");
inline const QString favorRight = QStringLiteral("view.favor-right-changes");
inline const QString detached = QStringLiteral("view.detached-output-pane");
inline const QString centerPane = QStringLiteral("view.center-pane");

} // namespace chrono_compare::merge_command_ids
