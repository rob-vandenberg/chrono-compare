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
// picture_command_ids.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

// The commands of a Picture Compare, besides those every session has.
namespace chrono_compare::picture_command_ids {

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

inline const QString copy = QStringLiteral("edit.copy");

inline const QString nextDifferenceFiles = QStringLiteral("search.next-difference-files");
inline const QString previousDifferenceFiles = QStringLiteral("search.previous-difference-files");
inline const QString copyRightOpenNext = QStringLiteral("search.copy-file-to-right-and-open-next");
inline const QString copyLeftOpenNext = QStringLiteral("search.copy-file-to-left-and-open-next");

inline const QString toleranceMode = QStringLiteral("view.tolerance-mode");
inline const QString rangeMode = QStringLiteral("view.mismatch-range-mode");
inline const QString blendMode = QStringLiteral("view.blend-mode");
inline const QString ignoreUnimportant = QStringLiteral("view.ignore-unimportant");
inline const QString autoScale = QStringLiteral("view.auto-scale");
inline const QString rotateRight = QStringLiteral("view.rotate-clockwise");
inline const QString rotateLeft = QStringLiteral("view.rotate-counterclockwise");
inline const QString flipHorizontally = QStringLiteral("view.flip-horizontally");
inline const QString flipVertically = QStringLiteral("view.flip-vertically");
inline const QString resetOffset = QStringLiteral("view.reset-difference-offset");
inline const QString compareMetadata = QStringLiteral("view.compare-metadata");
inline const QString visibleWhitespace = QStringLiteral("view.visible-whitespace");
inline const QString displayFont = QStringLiteral("view.display-font");
inline const QString increaseFont = QStringLiteral("view.increase-display-font-size");
inline const QString decreaseFont = QStringLiteral("view.decrease-display-font-size");
inline const QString resetFont = QStringLiteral("view.reset-display-font-size");
inline const QString blendToggle = QStringLiteral("view.blend-toggle");
inline const QString fileInfo = QStringLiteral("view.file-info");
inline const QString fullScreen = QStringLiteral("view.full-screen");
inline const QString zoomIn = QStringLiteral("view.zoom-in");
inline const QString zoomOut = QStringLiteral("view.zoom-out");
inline const QString actualSize = QStringLiteral("view.actual-size");
inline const QString fitToWindow = QStringLiteral("view.fit-to-window");
inline const QString format = QStringLiteral("view.format");

} // namespace chrono_compare::picture_command_ids
