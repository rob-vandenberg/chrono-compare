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

#include "operations/operation_builders.h"

#include <QDir>

// --- Version ------------------------------------------------------------
// operation_builders.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

using folders::Side;

namespace {

QString fileNameOf(const QString& path)
{
    return path.section(QLatin1Char('/'), -1);
}

QStringList parentParts(const QString& path)
{
    QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (!parts.isEmpty())
        parts.removeLast();
    return parts;
}

Action actionOn(ActionKind kind, const OperationItem& item, Side side)
{
    Action action;
    action.kind = kind;
    action.source = item.path(side);
    action.relativePath = item.relativePath;
    action.withContents = item.withContents;
    return action;
}

Action actionToOtherSide(ActionKind kind, const OperationItem& item, Side from)
{
    Action action = actionOn(kind, item, from);
    action.target = item.path(from == Side::Left ? Side::Right : Side::Left);
    return action;
}

// How many folders all the paths have in common at their start.
qsizetype commonFolders(const QStringList& paths)
{
    const QStringList first = parentParts(paths.first());
    qsizetype common = first.size();
    for (const QString& path : paths) {
        const QStringList parts = parentParts(path);
        qsizetype same = 0;
        while (same < common && same < parts.size() && parts.at(same) == first.at(same))
            ++same;
        common = same;
    }
    return common;
}

} // namespace

QList<OperationItem> effectiveSelection(const QList<OperationItem>& items)
{
    QList<OperationItem> result;
    for (const OperationItem& item : items) {
        OperationItem kept = item;
        if (item.isOpenFolder) {
            const QString inside = item.relativePath.isEmpty() ? QString() : item.relativePath + QLatin1Char('/');
            for (const OperationItem& other : items) {
                if (other.relativePath == item.relativePath || !other.relativePath.startsWith(inside))
                    continue;
                kept.leftSelected = kept.leftSelected && !other.leftSelected;
                kept.rightSelected = kept.rightSelected && !other.rightSelected;
            }
        }
        if (kept.leftSelected || kept.rightSelected)
            result.append(kept);
    }
    return result;
}

QStringList structuredPaths(const QStringList& relativePaths, FolderStructure structure)
{
    if (structure == FolderStructure::KeepBase || relativePaths.isEmpty())
        return relativePaths;
    const qsizetype common = structure == FolderStructure::KeepRelative ? commonFolders(relativePaths) : 0;
    QStringList result;
    for (const QString& path : relativePaths) {
        result.append(structure == FolderStructure::DoNotKeep
                          ? fileNameOf(path)
                          : path.split(QLatin1Char('/'), Qt::SkipEmptyParts).sliced(common).join(QLatin1Char('/')));
    }
    return result;
}

QList<Action> actionsToSide(ActionKind kind, const QList<OperationItem>& items, Side from)
{
    QList<Action> actions;
    for (const OperationItem& item : items) {
        if (item.isSelected(from))
            actions.append(actionToOtherSide(kind, item, from));
    }
    return actions;
}

QList<Action> exchangeActions(const QList<OperationItem>& items)
{
    QList<Action> actions;
    for (const OperationItem& item : items)
        actions.append(actionToOtherSide(ActionKind::Exchange, item, Side::Left));
    return actions;
}

QList<Action> actionsToFolder(ActionKind kind, const QList<OperationItem>& items, Side from, const QString& folder,
                              FolderStructure structure)
{
    QList<OperationItem> selected;
    QStringList relativePaths;
    for (const OperationItem& item : items) {
        if (item.isSelected(from)) {
            selected.append(item);
            relativePaths.append(item.relativePath);
        }
    }
    const QStringList paths = structuredPaths(relativePaths, structure);
    QList<Action> actions;
    for (qsizetype i = 0; i < selected.size(); ++i) {
        Action action = actionOn(kind, selected.at(i), from);
        action.target = QDir(folder).filePath(paths.at(i));
        action.confirmReplacing = true;
        actions.append(action);
    }
    return actions;
}

QList<Action> deleteActions(const QList<OperationItem>& items, bool left, bool right)
{
    QList<Action> actions;
    for (const OperationItem& item : items) {
        if (left && item.leftSelected)
            actions.append(actionOn(ActionKind::Delete, item, Side::Left));
        if (right && item.rightSelected)
            actions.append(actionOn(ActionKind::Delete, item, Side::Right));
    }
    return actions;
}

QList<Action> permissionActions(const QList<OperationItem>& items, quint32 set, quint32 clear)
{
    QList<Action> actions;
    for (const OperationItem& item : items) {
        for (const Side side : {Side::Left, Side::Right}) {
            if (!item.isSelected(side))
                continue;
            Action action = actionOn(ActionKind::SetPermissions, item, side);
            action.setPermissions = set;
            action.clearPermissions = clear;
            actions.append(action);
        }
    }
    return actions;
}

QList<Action> touchActions(const QList<OperationItem>& items, const std::optional<QDateTime>& time)
{
    QList<Action> actions;
    for (const OperationItem& item : items) {
        for (const Side side : {Side::Left, Side::Right}) {
            if (!item.isSelected(side))
                continue;
            Action action = actionToOtherSide(ActionKind::Touch, item, side);
            action.modified = time;
            actions.append(action);
        }
    }
    return actions;
}

QList<Action> renameActions(const QStringList& paths, const QStringList& newNames)
{
    QList<Action> actions;
    for (qsizetype i = 0; i < paths.size() && i < newNames.size(); ++i) {
        const QString& path = paths.at(i);
        if (newNames.at(i) == fileNameOf(path))
            continue;
        Action action;
        action.kind = ActionKind::Rename;
        action.source = path;
        action.target = path.first(path.lastIndexOf(QLatin1Char('/')) + 1) + newNames.at(i);
        action.relativePath = fileNameOf(path);
        actions.append(action);
    }
    return actions;
}

QList<Action> newFolderActions(const QStringList& paths)
{
    QList<Action> actions;
    for (const QString& path : paths) {
        Action action;
        action.kind = ActionKind::NewFolder;
        action.target = path;
        action.relativePath = fileNameOf(path);
        actions.append(action);
    }
    return actions;
}

QList<Action> synchronizeActions(const QList<SynchronizeItem>& plan)
{
    QList<Action> actions;
    for (const SynchronizeItem& planned : plan) {
        const OperationItem& item = planned.item;
        switch (planned.action) {
        case SynchronizeAction::Nothing:
            break;
        case SynchronizeAction::CopyToRight:
            actions.append(actionToOtherSide(ActionKind::Copy, item, Side::Left));
            break;
        case SynchronizeAction::CopyToLeft:
            actions.append(actionToOtherSide(ActionKind::Copy, item, Side::Right));
            break;
        case SynchronizeAction::MoveToRight:
            actions.append(actionToOtherSide(ActionKind::Move, item, Side::Left));
            break;
        case SynchronizeAction::MoveToLeft:
            actions.append(actionToOtherSide(ActionKind::Move, item, Side::Right));
            break;
        case SynchronizeAction::DeleteLeft:
            actions.append(actionOn(ActionKind::Delete, item, Side::Left));
            break;
        case SynchronizeAction::DeleteRight:
            actions.append(actionOn(ActionKind::Delete, item, Side::Right));
            break;
        case SynchronizeAction::DeleteBoth:
            actions.append(actionOn(ActionKind::Delete, item, Side::Left));
            actions.append(actionOn(ActionKind::Delete, item, Side::Right));
            break;
        }
    }
    return actions;
}

} // namespace chrono_compare::operations
