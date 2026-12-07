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
// text_compare_command_ids.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Open and save using a profile
// v0.0.12: Initial release

// The ids of the commands of the Text Compare view. Other views of files use
// the same ids for the same commands.
namespace chrono_compare::text_command_ids {

inline const QString swapSides = QStringLiteral("session.swap-sides");
inline const QString reload = QStringLiteral("session.reload-files");
inline const QString recompare = QStringLiteral("session.recompare-files");
inline const QString report = QStringLiteral("session.report");
inline const QString info = QStringLiteral("session.info");
inline const QString compareUsing = QStringLiteral("session.compare-files-using");
inline const QString mergeFiles = QStringLiteral("session.merge-files");
inline const QString compareParents = QStringLiteral("session.compare-parent-folders");

inline const QString openFile = QStringLiteral("file.open");
inline const QString openUsingProfile = QStringLiteral("file.open-using-profile");
inline const QString saveUsingProfileAs = QStringLiteral("file.save-using-profile-as");
inline const QString openClipboard = QStringLiteral("file.open-clipboard");
inline const QString openWith = QStringLiteral("file.open-with");
inline const QString saveFile = QStringLiteral("file.save");
inline const QString saveFileAs = QStringLiteral("file.save-as");

inline const QString undo = QStringLiteral("edit.undo");
inline const QString redo = QStringLiteral("edit.redo");
inline const QString alignWith = QStringLiteral("edit.align-with");
inline const QString isolate = QStringLiteral("edit.isolate");
inline const QString replacement = QStringLiteral("edit.replacement");
inline const QString copyToSide = QStringLiteral("edit.copy-to-other-side");
inline const QString copyToLeft = QStringLiteral("edit.copy-to-left");
inline const QString copyToRight = QStringLiteral("edit.copy-to-right");
inline const QString copyLineToSide = QStringLiteral("edit.copy-line-to-other-side");
inline const QString copyLineToLeft = QStringLiteral("edit.copy-line-to-left");
inline const QString copyLineToRight = QStringLiteral("edit.copy-line-to-right");
inline const QString increaseIndent = QStringLiteral("edit.increase-indent");
inline const QString decreaseIndent = QStringLiteral("edit.decrease-indent");
inline const QString cut = QStringLiteral("edit.cut");
inline const QString copy = QStringLiteral("edit.copy");
inline const QString paste = QStringLiteral("edit.paste");
inline const QString deleteSelection = QStringLiteral("edit.delete");
inline const QString deleteLine = QStringLiteral("edit.delete-line");
inline const QString deleteToStartOfLine = QStringLiteral("edit.delete-to-start-of-line");
inline const QString deleteToEndOfLine = QStringLiteral("edit.delete-to-end-of-line");
inline const QString deleteWord = QStringLiteral("edit.delete-word");
inline const QString deleteToStartOfWord = QStringLiteral("edit.delete-to-start-of-word");
inline const QString deleteToEndOfWord = QStringLiteral("edit.delete-to-end-of-word");
inline const QString insertLineBefore = QStringLiteral("edit.insert-line-before");
inline const QString insertLineAfter = QStringLiteral("edit.insert-line-after");
inline const QString selectAll = QStringLiteral("edit.select-all");
inline const QString selectSection = QStringLiteral("edit.select-section");
inline const QString compareToClipboard = QStringLiteral("edit.compare-selection-to-clipboard");
inline const QString trimTrailing = QStringLiteral("edit.trim-trailing-whitespace");
inline const QString spacesToTabs = QStringLiteral("edit.leading-spaces-to-tabs");
inline const QString tabsToSpaces = QStringLiteral("edit.tabs-to-spaces");
inline const QString endingsWindows = QStringLiteral("edit.line-endings-windows");
inline const QString endingsUnix = QStringLiteral("edit.line-endings-unix");
inline const QString endingsMac = QStringLiteral("edit.line-endings-mac");
inline const QString fullEdit = QStringLiteral("edit.full-edit");

inline const QString nextDifference = QStringLiteral("search.next-difference");
inline const QString previousDifference = QStringLiteral("search.previous-difference");
inline const QString nextSection = QStringLiteral("search.next-section");
inline const QString previousSection = QStringLiteral("search.previous-section");
inline const QString nextFiles = QStringLiteral("search.next-difference-files");
inline const QString previousFiles = QStringLiteral("search.previous-difference-files");
inline const QString copyRightAndNext = QStringLiteral("search.copy-file-to-right-and-next");
inline const QString copyLeftAndNext = QStringLiteral("search.copy-file-to-left-and-next");
inline const QString nextReplacement = QStringLiteral("search.next-replacement");
inline const QString previousReplacement = QStringLiteral("search.previous-replacement");
inline const QString nextEdit = QStringLiteral("search.next-edit");
inline const QString previousEdit = QStringLiteral("search.previous-edit");
inline const QString find = QStringLiteral("search.find");
inline const QString replace = QStringLiteral("search.replace");
inline const QString findNext = QStringLiteral("search.find-next");
inline const QString findPrevious = QStringLiteral("search.find-previous");
inline const QString goTo = QStringLiteral("search.go-to");
inline const QString toggleBookmark = QStringLiteral("search.toggle-bookmark-"); // and the number
inline const QString goToBookmark = QStringLiteral("search.go-to-bookmark-");
inline const QString clearBookmarks = QStringLiteral("search.clear-bookmarks");

inline const QString filters = QStringLiteral("view.display-filters");
inline const QString showAll = QStringLiteral("view.show-all");
inline const QString showDifferences = QStringLiteral("view.show-differences");
inline const QString showSame = QStringLiteral("view.show-same");
inline const QString showNone = QStringLiteral("view.show-none");
inline const QString showContext = QStringLiteral("view.show-context");
inline const QString ignoreUnimportant = QStringLiteral("view.ignore-unimportant");
inline const QString ignored = QStringLiteral("view.ignored");
inline const QString visibleWhitespace = QStringLiteral("view.visible-whitespace");
inline const QString lineNumbers = QStringLiteral("view.line-numbers");
inline const QString syntaxHighlighting = QStringLiteral("view.syntax-highlighting");
inline const QString wordWrap = QStringLiteral("view.word-wrap");
inline const QString displayFont = QStringLiteral("view.display-font");
inline const QString increaseFont = QStringLiteral("view.increase-font-size");
inline const QString decreaseFont = QStringLiteral("view.decrease-font-size");
inline const QString resetFont = QStringLiteral("view.reset-font-size");
inline const QString sideBySide = QStringLiteral("view.side-by-side");
inline const QString overUnder = QStringLiteral("view.over-under");
inline const QString thumbnail = QStringLiteral("view.thumbnail");
inline const QString textDetails = QStringLiteral("view.text-details");
inline const QString hexDetails = QStringLiteral("view.hex-details");
inline const QString alignmentDetails = QStringLiteral("view.alignment-details");
inline const QString ruler = QStringLiteral("view.ruler");
inline const QString fileInfo = QStringLiteral("view.file-info");
inline const QString format = QStringLiteral("view.format");

} // namespace chrono_compare::text_command_ids
