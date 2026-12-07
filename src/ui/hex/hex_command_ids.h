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
// hex_command_ids.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

// The commands of a Hex Compare, besides those every session has.
namespace chrono_compare::hex_command_ids {

inline const QString swapSides = QStringLiteral("session.swap-sides");
inline const QString reload = QStringLiteral("session.reload-files");
inline const QString recompare = QStringLiteral("session.recompare-files");
inline const QString report = QStringLiteral("session.report");
inline const QString info = QStringLiteral("session.info");
inline const QString compareUsing = QStringLiteral("session.compare-files-using");
inline const QString compareParents = QStringLiteral("session.compare-parent-folders");

inline const QString openFile = QStringLiteral("file.open");
inline const QString openOnFileSystem = QStringLiteral("file.open-on-file-system");
inline const QString openUsingProfile = QStringLiteral("file.open-using-profile");
inline const QString openClipboard = QStringLiteral("file.open-clipboard");
inline const QString openWith = QStringLiteral("file.open-with");
inline const QString saveFile = QStringLiteral("file.save");
inline const QString saveFileAs = QStringLiteral("file.save-as");
inline const QString saveOnFileSystemAs = QStringLiteral("file.save-on-file-system-as");
inline const QString saveUsingProfileAs = QStringLiteral("file.save-using-profile-as");

inline const QString undo = QStringLiteral("edit.undo");
inline const QString redo = QStringLiteral("edit.redo");
inline const QString copyToRight = QStringLiteral("edit.copy-to-right");
inline const QString copyToLeft = QStringLiteral("edit.copy-to-left");
inline const QString copyToOtherSide = QStringLiteral("edit.copy-to-other-side");
inline const QString cut = QStringLiteral("edit.cut");
inline const QString copy = QStringLiteral("edit.copy");
inline const QString paste = QStringLiteral("edit.paste");
inline const QString remove = QStringLiteral("edit.delete");
inline const QString selectAll = QStringLiteral("edit.select-all");

inline const QString nextDifference = QStringLiteral("search.next-difference");
inline const QString previousDifference = QStringLiteral("search.previous-difference");
inline const QString nextDifferenceFiles = QStringLiteral("search.next-difference-files");
inline const QString previousDifferenceFiles = QStringLiteral("search.previous-difference-files");
inline const QString copyRightOpenNext = QStringLiteral("search.copy-file-to-right-and-open-next");
inline const QString copyLeftOpenNext = QStringLiteral("search.copy-file-to-left-and-open-next");
inline const QString find = QStringLiteral("search.find");
inline const QString replace = QStringLiteral("search.replace");
inline const QString findNext = QStringLiteral("search.find-next");
inline const QString findPrevious = QStringLiteral("search.find-previous");
inline const QString goTo = QStringLiteral("search.go-to");

inline const QString showAll = QStringLiteral("view.show-all");
inline const QString showDifferences = QStringLiteral("view.show-differences");
inline const QString showSame = QStringLiteral("view.show-same");
inline const QString byteAddress = QStringLiteral("view.byte-address");
inline const QString littleEndian = QStringLiteral("view.little-endian-values");
inline const QString bigEndian = QStringLiteral("view.big-endian-values");
inline const QString byteAddresses = QStringLiteral("view.byte-addresses");
inline const QString displayFont = QStringLiteral("view.display-font");
inline const QString increaseFont = QStringLiteral("view.increase-display-font-size");
inline const QString decreaseFont = QStringLiteral("view.decrease-display-font-size");
inline const QString resetFont = QStringLiteral("view.reset-display-font-size");
inline const QString layout = QStringLiteral("view.layout");
inline const QString sideBySide = QStringLiteral("view.side-by-side");
inline const QString overUnder = QStringLiteral("view.over-under");
inline const QString thumbnail = QStringLiteral("view.thumbnail");
inline const QString fileInfo = QStringLiteral("view.file-info");
inline const QString format = QStringLiteral("view.format");

} // namespace chrono_compare::hex_command_ids
