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

#include "folders/folder_entry.h"
#include "operations/operation_request.h"

#include <QStringList>

// --- Version ------------------------------------------------------------
// operation_builders.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// A line of the view: both paths are set, also where nothing is there yet.
struct OperationItem
{
    QString leftPath;
    QString rightPath;
    QString relativePath;
    bool leftSelected = true;
    bool rightSelected = true;
    bool isOpenFolder = false;
    bool withContents = true;

    const QString& path(folders::Side side) const { return side == folders::Side::Left ? leftPath : rightPath; }
    bool isSelected(folders::Side side) const
    {
        return side == folders::Side::Left ? leftSelected : rightSelected;
    }
};

// Without the open folders of which something inside is selected too.
QList<OperationItem> effectiveSelection(const QList<OperationItem>& items);

enum class FolderStructure { KeepRelative, KeepBase, DoNotKeep };

// The path below the target folder of each item, in their order.
QStringList structuredPaths(const QStringList& relativePaths, FolderStructure structure);

// Copy or Move to the other side of the items selected on the side they come from.
QList<Action> actionsToSide(ActionKind kind, const QList<OperationItem>& items, folders::Side from);
QList<Action> exchangeActions(const QList<OperationItem>& items);
QList<Action> actionsToFolder(ActionKind kind, const QList<OperationItem>& items, folders::Side from,
                              const QString& folder, FolderStructure structure);
QList<Action> deleteActions(const QList<OperationItem>& items, bool left, bool right);
QList<Action> permissionActions(const QList<OperationItem>& items, quint32 set, quint32 clear);
// Without a time: that of the other side.
QList<Action> touchActions(const QList<OperationItem>& items, const std::optional<QDateTime>& time);
// The new name of each path (rename_mask.h); the same name is no action.
QList<Action> renameActions(const QStringList& paths, const QStringList& newNames);
QList<Action> newFolderActions(const QStringList& paths);

enum class SynchronizeAction {
    Nothing,
    CopyToRight,
    CopyToLeft,
    MoveToRight,
    MoveToLeft,
    DeleteLeft,
    DeleteRight,
    DeleteBoth,
};

struct SynchronizeItem
{
    OperationItem item;
    SynchronizeAction action = SynchronizeAction::Nothing;
};

QList<Action> synchronizeActions(const QList<SynchronizeItem>& plan);

} // namespace chrono_compare::operations
