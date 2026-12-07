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

#include "folders/item_status.h"

#include <QJsonObject>
#include <QList>

// --- Version ------------------------------------------------------------
// sync_rules.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare::foldersync {

// What a synchronization does with one line.
enum class SyncAction : quint8 {
    LeaveAlone,
    CopyToRight,
    CopyToLeft,
    MoveToRight,
    MoveToLeft,
    DeleteLeft,
    DeleteRight,
    DeleteBoth,
    Prompt // left alone until the person chooses
};

// What is done with a line of each result.
struct SyncRules
{
    SyncAction leftNewer = SyncAction::LeaveAlone;
    SyncAction rightNewer = SyncAction::LeaveAlone;
    SyncAction leftOrphan = SyncAction::LeaveAlone;
    SyncAction rightOrphan = SyncAction::LeaveAlone;
    SyncAction different = SyncAction::LeaveAlone;
    SyncAction same = SyncAction::LeaveAlone;

    bool operator==(const SyncRules&) const = default;

    // A line that could not be compared is always left alone.
    SyncAction actionFor(folders::ItemStatus status) const;
};

enum class SyncPreset { UpdateLeft, UpdateRight, UpdateBoth, MirrorToLeft, MirrorToRight, Custom };

SyncRules rulesOf(SyncPreset preset); // of Custom: nothing is done
SyncPreset presetOf(const SyncRules& rules);

// The choices for a line of that result, in the order they are offered.
QList<SyncAction> possibleActions(folders::ItemStatus status);

// What a Folder Sync session remembers besides its folder settings.
struct SyncSettings
{
    SyncRules rules = rulesOf(SyncPreset::UpdateBoth);
    bool syncEmptyFolders = true;
    bool useTrash = false;

    bool operator==(const SyncSettings&) const = default;

    QJsonObject toJson() const;
    // A value that is missing or makes no sense keeps its default.
    static SyncSettings fromJson(const QJsonObject& json);
};

} // namespace chrono_compare::foldersync
