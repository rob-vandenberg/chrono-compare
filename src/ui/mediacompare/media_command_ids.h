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
// media_command_ids.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

// The commands of a Media Compare, besides those every session has.
namespace chrono_compare::media_command_ids {

inline const QString swapSides = QStringLiteral("session.swap-sides");
inline const QString reload = QStringLiteral("session.reload-files");
inline const QString recompare = QStringLiteral("session.recompare-files");
inline const QString report = QStringLiteral("session.report");
inline const QString info = QStringLiteral("session.info");
inline const QString playBoth = QStringLiteral("session.play-both");
inline const QString compareUsing = QStringLiteral("session.compare-files-using");
inline const QString compareParents = QStringLiteral("session.compare-parent-folders");

inline const QString openFile = QStringLiteral("file.open");
inline const QString openOnFileSystem = QStringLiteral("file.open-on-file-system");
inline const QString openUsingProfile = QStringLiteral("file.open-using-profile");
inline const QString play = QStringLiteral("file.play");
inline const QString openWith = QStringLiteral("file.open-with");

inline const QString copy = QStringLiteral("edit.copy");
inline const QString selectAll = QStringLiteral("edit.select-all");

inline const QString nextDifference = QStringLiteral("search.next-difference");
inline const QString previousDifference = QStringLiteral("search.previous-difference");
inline const QString nextDifferenceFiles = QStringLiteral("search.next-difference-files");
inline const QString previousDifferenceFiles = QStringLiteral("search.previous-difference-files");
inline const QString copyRightOpenNext = QStringLiteral("search.copy-file-to-right-and-open-next");
inline const QString copyLeftOpenNext = QStringLiteral("search.copy-file-to-left-and-open-next");
inline const QString find = QStringLiteral("search.find");
inline const QString findNext = QStringLiteral("search.find-next");
inline const QString findPrevious = QStringLiteral("search.find-previous");

inline const QString showAll = QStringLiteral("view.show-all");
inline const QString showDifferences = QStringLiteral("view.show-differences");
inline const QString showSame = QStringLiteral("view.show-same");
inline const QString showNone = QStringLiteral("view.show-none");
inline const QString ignoreUnimportant = QStringLiteral("view.ignore-unimportant");
inline const QString itemIsImportant = QStringLiteral("view.item-is-important");
inline const QString visibleWhitespace = QStringLiteral("view.visible-whitespace");
inline const QString displayFont = QStringLiteral("view.display-font");
inline const QString increaseFont = QStringLiteral("view.increase-display-font-size");
inline const QString decreaseFont = QStringLiteral("view.decrease-display-font-size");
inline const QString resetFont = QStringLiteral("view.reset-display-font-size");
inline const QString sideBySide = QStringLiteral("view.side-by-side");
inline const QString overUnder = QStringLiteral("view.over-under");
inline const QString textDetails = QStringLiteral("view.text-details");
inline const QString fileInfo = QStringLiteral("view.file-info");

} // namespace chrono_compare::media_command_ids
