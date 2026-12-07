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

#include "folder_entry.h"
#include "item_status.h"

#include <array>

// --- Version ------------------------------------------------------------
// folder_summary.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

using StatusCounts = std::array<quint32, itemStatusCount>;

// What a folder holds, all its subfolders included. Excluded items are not counted, except in excludedFiles.
struct FolderSummary
{
    // Files by status: [0] with unimportant differences as differences, [1] with them as the same.
    std::array<StatusCounts, 2> files{};
    StatusCounts folders{};        // subfolders that are orphans, or the same because both are empty
    PerSide<qint64> bytes{};
    PerSide<quint32> fileCount{};
    PerSide<quint32> folderCount{};
    PerSide<quint32> unscanned{};  // folders whose size is not known yet
    quint32 pending = 0;           // folders on more than one side that were not scanned yet
    quint32 unscannedOrphans = 0;
    quint32 errors = 0;
    quint32 excludedFiles = 0;

    // Differences between two summaries are added up the tree; unsigned numbers wrap around and come out right.
    void add(const FolderSummary &other) { combine(other, true); }
    void subtract(const FolderSummary &other) { combine(other, false); }

    bool sizeIsKnown(Side side) const { return unscanned[index(side)] == 0; }

private:
    template<typename Number>
    static void change(Number &number, Number by, bool adding)
    {
        number = adding ? number + by : number - by;
    }

    template<typename Number, std::size_t count>
    static void change(std::array<Number, count> &numbers, const std::array<Number, count> &by, bool adding)
    {
        for (std::size_t i = 0; i < count; ++i)
            change(numbers[i], by[i], adding);
    }

    void combine(const FolderSummary &other, bool adding)
    {
        change(files, other.files, adding);
        change(folders, other.folders, adding);
        change(bytes, other.bytes, adding);
        change(fileCount, other.fileCount, adding);
        change(folderCount, other.folderCount, adding);
        change(unscanned, other.unscanned, adding);
        change(pending, other.pending, adding);
        change(unscannedOrphans, other.unscannedOrphans, adding);
        change(errors, other.errors, adding);
        change(excludedFiles, other.excludedFiles, adding);
    }
};

} // namespace chrono_compare::folders
