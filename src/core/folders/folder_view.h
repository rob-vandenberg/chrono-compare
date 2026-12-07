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

#include "folder_node.h"
#include "folder_settings.h"

// --- Version ------------------------------------------------------------
// folder_view.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Sorting without comparing names
// v0.0.3: Initial release

namespace chrono_compare::folders {

// The display filters of the menus.
enum class DisplayFilter {
    All,
    Differences,
    Same,
    NoOrphans,
    DifferencesNoOrphans,
    Orphans,
    LeftNewer,
    RightNewer,
    LeftNewerAndOrphans,
    RightNewerAndOrphans,
    LeftOrphans,
    RightOrphans,
    None
};

enum class MergeDisplayFilter { All, Changes, Conflicts, LeftChanges, RightChanges, Mergeable, Unchanged, None };

StatusSet statusesOf(DisplayFilter filter);
StatusSet statusesOf(MergeDisplayFilter filter);

// Whether a line is shown. Needs no look at what is inside a folder.
bool isShown(const FolderNode &node, const ViewSettings &view);

// The children that are shown, in order, folders first.
std::vector<const FolderNode *> shownChildren(const FolderNode &folder, const ViewSettings &view);

// Whether the sort column puts the first line before the second. Lines that are equal in it keep the order of their
// names, in which a folder keeps its children; a stable sort needs no more.
bool columnPutsBefore(const FolderNode &first, const FolderNode &second, const SortOrder &order);

// Sorts the children of a folder, given in the order they are kept in.
void sortChildren(std::vector<const FolderNode *> *children, const SortOrder &order);

// Whether the first line comes before the second.
bool comesBefore(const FolderNode &first, const FolderNode &second, const SortOrder &order);

// The colors that come together in the icon of a folder on one side.
struct FolderColors
{
    bool same = false;
    bool newerOrDifferent = false;
    bool older = false;
    bool orphan = false;
    bool unknown = false;
    // Merge
    bool leftChange = false;
    bool rightChange = false;
    bool mergeable = false;
    bool conflict = false;

    bool notScanned = false; // not opened, and nothing will scan it by itself
    bool waiting = false;    // hollow: not all of it was scanned yet
    bool error = false;

    bool operator==(const FolderColors &) const = default;
};

FolderColors folderColors(const FolderNode &folder, Side side, const ViewSettings &view);

// The numbers of the info window.
struct SideStatistics
{
    quint64 files = 0;
    quint64 folders = 0;
    qint64 bytes = 0;
    std::array<quint64, itemStatusCount> filesByStatus{};
    std::array<qint64, itemStatusCount> bytesByStatus{};
    std::array<quint64, itemStatusCount> foldersByStatus{};
};

struct FolderStatistics
{
    PerSide<SideStatistics> sides;
    quint64 unimportant = 0;
    quint64 excludedFiles = 0;
    quint64 errors = 0;
    bool isWhole = false; // everything was scanned
};

FolderStatistics statistics(const FolderNode &root, const ViewSettings &view);

// A sum of the files that are shown, for the status bar; counts one folder only, as it is displayed.
SideStatistics shownFiles(const FolderNode &folder, Side side, const ViewSettings &view);

} // namespace chrono_compare::folders
