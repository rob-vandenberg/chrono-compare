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

#include "content_tests.h"
#include "folder_summary.h"
#include "name_filter.h"
#include "quick_tests.h"

#include <array>
#include <memory>
#include <vector>

// --- Version ------------------------------------------------------------
// folder_node.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Archives among the files
// v0.0.3: Initial release

namespace chrono_compare::folders {

// The pairs a line can be compared in; without a center only the first.
enum class Pair : quint8 { LeftRight = 0, CenterLeft = 1, CenterRight = 2 };
inline constexpr std::array<Pair, 3> allPairs{Pair::LeftRight, Pair::CenterLeft, Pair::CenterRight};

inline constexpr std::size_t index(Pair pair)
{
    return static_cast<std::size_t>(pair);
}

inline constexpr Side firstSide(Pair pair)
{
    return pair == Pair::LeftRight ? Side::Left : Side::Center;
}

inline constexpr Side secondSide(Pair pair)
{
    return pair == Pair::CenterLeft ? Side::Left : Side::Right;
}

enum class ScanState : quint8 { NotScanned, Waiting, Scanned, Failed };

// Which subfolders are scanned after a folder: those the settings say, also those scanned before, or all of them.
enum class SubfolderScan : quint8 { AsConfigured, Refresh, All };

// One line of the comparison: an item on one side, or the items lined up on several. The windows only read it, on the
// thread of the FolderComparison that owns it.
class FolderNode
{
public:
    bool has(Side side) const { return entries[index(side)] != nullptr; }
    const FolderEntry *entry(Side side) const { return entries[index(side)].get(); }

    // The item of the first side that has one.
    const FolderEntry &anyEntry() const;
    int sidesPresent() const;
    bool isOrphan() const { return sidesPresent() == 1; }

    // Kept out by the filters on every side it has.
    bool isExcluded() const;

    // Shown only because the other side is not kept out.
    bool isExcludedOnlyOn(Side side) const;

    // The path relative to the base folder; empty for the base folder. The side may be one without an item: then the
    // path is that of the nearest folder that has one.
    QByteArray pathOnDisk(Side side) const;
    QString path(Side side) const;
    QString folderPath(Side side) const;

    // Whether the contents of this pair can be compared at all.
    bool canCompareContents(Pair pair) const;
    // By this method: what is only listed has a CRC at most.
    bool canCompareContents(Pair pair, ContentMethod method) const;

    FolderNode *parent = nullptr;
    std::vector<std::unique_ptr<FolderNode>> children; // in the order of their names, folders first
    PerSide<std::unique_ptr<FolderEntry>> entries;
    PerSide<FilterState> filters{};
    PerSide<QString> errors; // why a folder could not be read, or a file could not be compared
    std::array<QuickResult, 3> quick;
    std::array<ContentResult, 3> contents{};
    std::optional<bool> canMerge;
    std::array<ItemStatus, 2> status{}; // [1]: with unimportant differences as the same
    ScanState scanState = ScanState::NotScanned;
    bool isFolder = false;
    bool isSortedAsFile = false;   // an archive opened as a folder keeps its place among the files
    bool isLoop = false;           // leads back to a folder it lies in; never scanned
    bool isIgnored = false;        // the person said to suppress its differences
    bool otherSideUncertain = false; // the other side could not be read in full, so this may be no orphan
    bool hasCenterSide = false;      // a common ancestor takes part in the comparison
    bool isMerge = false;
    std::unique_ptr<FolderSummary> summary; // folders only

    // For the FolderComparison alone.
    quint64 scanJob = 0;
    bool isInScanQueue = false;
    SubfolderScan subfolders = SubfolderScan::AsConfigured;
    std::optional<ContentMethod> compareWhenScanned;
};

// The result of a line from all that is known of it.
void updateStatus(FolderNode *node, const ComparisonSettings &settings);

// What a line adds to the summary of the folder it is in.
FolderSummary contribution(const FolderNode &node);

// A folder's summary from its children.
void recalculateSummary(FolderNode *folder);

// Adds a change of one line to all the folders above it.
void changeAncestors(FolderNode *node, const FolderSummary &before, const FolderSummary &after);

} // namespace chrono_compare::folders
