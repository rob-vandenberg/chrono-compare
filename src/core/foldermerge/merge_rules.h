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

#include "folders/folder_node.h"

#include <QJsonObject>

// --- Version ------------------------------------------------------------
// merge_rules.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare::foldermerge {

// Where the result goes: one of the two versions, or a folder of its own.
enum class MergeTarget { Left, Right, Other };

// What a merge does with one line.
enum class MergeAction {
    None, // the target is as it must be, or the line could not be compared
    TakeLeft,
    TakeCenter,
    TakeRight,
    Delete,
    Automatic, // both changed it, and the changes can be put together
    Manual     // a conflict: left for the person
};

MergeAction mergeActionOf(const folders::FolderNode& node, MergeTarget target, bool ignoreUnimportant);

// What a Folder Merge session remembers besides its folder settings.
struct MergeSettings
{
    MergeTarget target = MergeTarget::Other;
    bool showCenter = true;

    bool operator==(const MergeSettings&) const = default;

    QJsonObject toJson() const;
    static MergeSettings fromJson(const QJsonObject& json);
};

} // namespace chrono_compare::foldermerge
