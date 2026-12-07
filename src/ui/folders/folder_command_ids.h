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
// folder_command_ids.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

// The commands of the folder views. Those without "folder-compare" are meant for every folder session.
namespace chrono_compare::folder_command_ids {

inline const QString swap = QStringLiteral("folder.swap");
inline const QString back = QStringLiteral("folder.back");
inline const QString forward = QStringLiteral("folder.forward");
inline const QString browseLeft = QStringLiteral("folder.browse-left");
inline const QString browseRight = QStringLiteral("folder.browse-right");
inline const QString upLeft = QStringLiteral("folder.up-left");
inline const QString upRight = QStringLiteral("folder.up-right");
inline const QString upBoth = QStringLiteral("folder.up-both");
inline const QString report = QStringLiteral("folder.report");
inline const QString info = QStringLiteral("folder.info");
inline const QString mergeBaseFolders = QStringLiteral("folder.merge-base-folders");
inline const QString syncBaseFolders = QStringLiteral("folder.sync-base-folders");
inline const QString compareParentFolders = QStringLiteral("folder.compare-parent-folders");

inline const QString open = QStringLiteral("folder.open");
inline const QString openSubfolders = QStringLiteral("folder.open-subfolders");
inline const QString closeSubfolders = QStringLiteral("folder.close-subfolders");
inline const QString setAsBase = QStringLiteral("folder.set-as-base");
inline const QString setAsBaseOnOtherSide = QStringLiteral("folder.set-as-base-on-other-side");
inline const QString openInNewView = QStringLiteral("folder.open-in-new-view");
inline const QString openWith = QStringLiteral("folder.open-with");
inline const QString quickCompare = QStringLiteral("folder.quick-compare");
inline const QString compareTo = QStringLiteral("folder.compare-to");
inline const QString alignWith = QStringLiteral("folder.align-with");
inline const QString compareContents = QStringLiteral("folder.compare-contents");
inline const QString copyToRight = QStringLiteral("folder.copy-to-right");
inline const QString copyToLeft = QStringLiteral("folder.copy-to-left");
inline const QString copyToSide = QStringLiteral("folder.copy-to-side");
inline const QString copyToOtherSide = QStringLiteral("folder.copy-to-other-side");
inline const QString moveToRight = QStringLiteral("folder.move-to-right");
inline const QString moveToLeft = QStringLiteral("folder.move-to-left");
inline const QString moveToSide = QStringLiteral("folder.move-to-side");
inline const QString moveToOtherSide = QStringLiteral("folder.move-to-other-side");
inline const QString exchange = QStringLiteral("folder.exchange");
inline const QString copyToFolder = QStringLiteral("folder.copy-to-folder");
inline const QString moveToFolder = QStringLiteral("folder.move-to-folder");
inline const QString deleteItems = QStringLiteral("folder.delete");
inline const QString rename = QStringLiteral("folder.rename");
inline const QString attributes = QStringLiteral("folder.attributes");
inline const QString touch = QStringLiteral("folder.touch");
inline const QString exclude = QStringLiteral("folder.exclude");
inline const QString newFolder = QStringLiteral("folder.new-folder");
inline const QString copyFilename = QStringLiteral("folder.copy-filename");
inline const QString ignored = QStringLiteral("folder.ignored");
inline const QString refreshSelection = QStringLiteral("folder.refresh-selection");
inline const QString fileReport = QStringLiteral("folder.file-report");
inline const QString updateRight = QStringLiteral("folder.update-right");
inline const QString updateLeft = QStringLiteral("folder.update-left");
inline const QString updateBoth = QStringLiteral("folder.update-both");
inline const QString mirrorToRight = QStringLiteral("folder.mirror-to-right");
inline const QString mirrorToLeft = QStringLiteral("folder.mirror-to-left");

inline const QString expandAll = QStringLiteral("folder.expand-all");
inline const QString collapseAll = QStringLiteral("folder.collapse-all");
inline const QString selectAll = QStringLiteral("folder.select-all");
inline const QString selectAllFiles = QStringLiteral("folder.select-all-files");
inline const QString selectNewerLeft = QStringLiteral("folder.select-newer-left");
inline const QString selectNewerRight = QStringLiteral("folder.select-newer-right");
inline const QString selectNewerBoth = QStringLiteral("folder.select-newer-both");
inline const QString selectOrphansLeft = QStringLiteral("folder.select-orphans-left");
inline const QString selectOrphansRight = QStringLiteral("folder.select-orphans-right");
inline const QString selectOrphansBoth = QStringLiteral("folder.select-orphans-both");
inline const QString invertSelection = QStringLiteral("folder.invert-selection");
inline const QString refresh = QStringLiteral("folder.refresh");
inline const QString fullRefresh = QStringLiteral("folder.full-refresh");
inline const QString stop = QStringLiteral("folder.stop");

inline const QString nextDifference = QStringLiteral("folder.next-difference");
inline const QString previousDifference = QStringLiteral("folder.previous-difference");
inline const QString findFilename = QStringLiteral("folder.find-filename");
inline const QString findNextFilename = QStringLiteral("folder.find-next-filename");
inline const QString findPreviousFilename = QStringLiteral("folder.find-previous-filename");

inline const QString showFilter = QStringLiteral("folder.show-%1");      // the display filters, by number
inline const QString toggleStatus = QStringLiteral("folder.toggle-%1");  // the toggles, by number
inline const QString differences = QStringLiteral("folder.differences"); // the toolbar's button with the filters
inline const QString structure = QStringLiteral("folder.structure-%1");  // by number
inline const QString structureMenu = QStringLiteral("folder.structure");
inline const QString ignoreUnimportant = QStringLiteral("folder.ignore-unimportant");
inline const QString suppressFilters = QStringLiteral("folder.suppress-filters");
inline const QString column = QStringLiteral("folder.column-%1");        // by number
inline const QString legend = QStringLiteral("folder.legend");
inline const QString log = QStringLiteral("folder.log");
inline const QString filterEdit = QStringLiteral("folder.filter-edit");
inline const QString filters = QStringLiteral("folder.filters");

} // namespace chrono_compare::folder_command_ids
