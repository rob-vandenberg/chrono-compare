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
#include "other_filters.h"

// --- Version ------------------------------------------------------------
// folder_scan.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Archives as folders
// v0.0.3: Initial release

namespace chrono_compare::folders {

// What every scan of one comparison needs; shared by the worker threads and never changed.
struct ScanSetup
{
    ScanSetup(PerSide<std::shared_ptr<const FolderSource>> fromSources, const FolderSettings &fromSettings,
              bool forMerge);

    PerSide<std::shared_ptr<const FolderSource>> sources;
    FolderSettings settings;
    NameFilter nameFilter;
    OtherFilters otherFilters;
    bool isMerge;
};

// One folder to be scanned, or the sides of it that are there.
struct ScanRequest
{
    PerSide<bool> present{};
    PerSide<QByteArray> paths;
    PerSide<FilterState> filters{};
    PerSide<QSet<QByteArray>> openedArchives; // the paths of archives the person opened as folders
    PerSide<std::vector<FolderIdentity>> ancestors; // to find links that lead back
};

struct ScanOutcome
{
    PerSide<QString> errors;             // a side that could not be read in full: the folder failed
    PerSide<FolderIdentity> identities;
    std::vector<std::unique_ptr<FolderNode>> children;
    QStringList messages;

    bool failed() const;
};

// Both run on a worker thread. The second reads the whole trees and lines up all files, whatever folder they are in.
ScanOutcome scanFolder(const ScanSetup &setup, const ScanRequest &request, const JobToken &token);
ScanOutcome scanFlat(const ScanSetup &setup, const JobToken &token);

} // namespace chrono_compare::folders
