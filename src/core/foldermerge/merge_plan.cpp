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

#include "foldermerge/merge_plan.h"

#include "foldersync/sync_plan.h"

#include <utility>

// --- Version ------------------------------------------------------------
// merge_plan.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare::foldermerge {

using folders::allSides;
using folders::FolderEntry;
using folders::FolderNode;
using folders::index;
using folders::ItemStatus;
using folders::ScanState;
using folders::Side;
using foldersync::pathOnSide;
using operations::Action;
using operations::ActionKind;

namespace {

constexpr qsizetype mostNamed = 200; // for the log

QString inFolder(const QString& base, const QByteArray& path)
{
    const QString relative = QString::fromUtf8(path);
    return base.endsWith(QLatin1Char('/')) ? base + relative : base + QLatin1Char('/') + relative;
}

// Nothing for a link: what is looked at is not always the link.
std::optional<operations::ItemVersion> versionOf(const FolderNode& node, Side side)
{
    const FolderEntry* entry = node.entry(side);
    if (entry == nullptr) {
        return operations::ItemVersion{false, 0, 0};
    }
    if (entry->isLink) {
        return std::nullopt;
    }
    return operations::ItemVersion{true, entry->size, entry->modified};
}

std::optional<Side> targetSide(MergeTarget target)
{
    switch (target) {
    case MergeTarget::Left:
        return Side::Left;
    case MergeTarget::Right:
        return Side::Right;
    case MergeTarget::Other:
        break;
    }
    return std::nullopt;
}

Side sideOf(MergeAction action)
{
    return action == MergeAction::TakeLeft     ? Side::Left
         : action == MergeAction::TakeCenter ? Side::Center
                                               : Side::Right;
}

} // namespace

MergePlan::MergePlan(Options options)
    : m_options(std::move(options))
{
}

QString MergePlan::sourcePath(const FolderNode& node, Side side) const
{
    return inFolder(m_options.baseFolders[index(side)], pathOnSide(node, side));
}

QString MergePlan::targetPath(const FolderNode& node, Side from) const
{
    const std::optional<Side> side = targetSide(m_options.target);
    return inFolder(m_options.output, pathOnSide(node, side.value_or(from)));
}

bool MergePlan::isUsable(const FolderNode& node) const
{
    for (const Side side : allSides) {
        if (node.has(side) && !foldersync::isUsablePath(node.pathOnDisk(side))) {
            return false;
        }
    }
    return !node.isFolder || (!node.isLoop && node.scanState == ScanState::Scanned);
}

void MergePlan::leaveAlone(const FolderNode& node)
{
    ++m_totals.uncompared;
    if (m_leftAlone.size() < mostNamed) {
        for (const Side side : allSides) {
            if (node.has(side)) {
                m_leftAlone.append(node.path(side));
                break;
            }
        }
    }
}

Action MergePlan::copyOf(const FolderNode& node, Side from) const
{
    Action action;
    action.kind = ActionKind::Copy;
    action.source = sourcePath(node, from);
    action.target = targetPath(node, from);
    action.relativePath = QString::fromUtf8(pathOnSide(node, from));
    action.withContents = false;
    action.confirmReplacing = true;
    if (!node.isFolder) {
        action.sourceAsSeen = versionOf(node, from);
        if (const std::optional<Side> side = targetSide(m_options.target)) {
            action.targetAsSeen = versionOf(node, *side);
        }
    }
    return action;
}

void MergePlan::addFileCopy(const FolderNode& node, Side from)
{
    ++m_totals.copies;
    m_totals.bytes += node.entry(from)->size;
    m_actions.append(copyOf(node, from));
}

// The folder itself, made before what is put in it.
void MergePlan::addFolder(const FolderNode& node, Side from, qsizetype place)
{
    ++m_totals.folders;
    m_actions.insert(place, copyOf(node, from));
}

void MergePlan::addCopy(const FolderNode& node, Side from)
{
    if (!node.has(from) || (m_options.takesPart && !m_options.takesPart(node))) {
        return;
    }
    if (!isUsable(node)) {
        leaveAlone(node);
        return;
    }
    if (!node.isFolder) {
        addFileCopy(node, from);
        return;
    }
    const qsizetype place = m_actions.size();
    for (const auto& child : node.children) {
        addCopy(*child, from);
    }
    addFolder(node, from, place);
}

void MergePlan::addMerge(const FolderNode& node)
{
    if (m_options.takesPart && !m_options.takesPart(node)) {
        return;
    }
    const ItemStatus status = node.status[m_options.ignoreUnimportant ? 1 : 0];
    if (!isUsable(node) || status == ItemStatus::Unknown || status == ItemStatus::Error) {
        leaveAlone(node);
        return;
    }
    const MergeAction action = mergeActionOf(node, m_options.target, m_options.ignoreUnimportant);
    const qsizetype place = m_actions.size();
    const qsizetype automaticBefore = m_automatic.size();
    for (const auto& child : node.children) {
        addMerge(*child);
    }
    switch (action) {
    case MergeAction::None:
        break;
    case MergeAction::TakeLeft:
    case MergeAction::TakeCenter:
    case MergeAction::TakeRight: {
        const Side from = sideOf(action);
        if (!node.isFolder) {
            addFileCopy(node, from);
            break;
        }
        // A folder of which nothing comes to the output only comes when it is empty itself.
        const bool isEmpty = node.children.empty();
        if (isEmpty || m_actions.size() > place || m_automatic.size() > automaticBefore) {
            addFolder(node, from, place);
        }
        break;
    }
    case MergeAction::Delete: {
        Action remove;
        remove.kind = ActionKind::Delete;
        remove.withContents = false;
        remove.onlyIfExists = true;
        // The name it has on the sides that still have it.
        const Side named = node.has(Side::Center) ? Side::Center : (node.has(Side::Left) ? Side::Left : Side::Right);
        remove.source = targetPath(node, named);
        remove.relativePath = QString::fromUtf8(pathOnSide(node, named));
        const std::optional<Side> side = targetSide(m_options.target);
        if (side && !node.has(*side)) {
            break;
        }
        // A link that was followed leads to what is not the merge's to take away.
        if (node.isFolder && side && node.entry(*side)->isLink) {
            leaveAlone(node);
            break;
        }
        if (!node.isFolder && side) {
            remove.sourceAsSeen = versionOf(node, *side);
        }
        ++m_totals.deletes;
        m_actions.append(remove);
        break;
    }
    case MergeAction::Automatic: {
        ++m_totals.automatic;
        AutomaticMerge merge;
        merge.left = sourcePath(node, Side::Left);
        merge.center = sourcePath(node, Side::Center);
        merge.right = sourcePath(node, Side::Right);
        merge.copy = copyOf(node, Side::Left);
        merge.copy.source.clear();
        merge.copy.sourceAsSeen.reset();
        m_automatic.append(merge);
        break;
    }
    case MergeAction::Manual:
        ++m_totals.conflicts;
        if (m_conflicts.size() < mostNamed) {
            m_conflicts.append(node.anyEntry().name.isEmpty() ? QString() : node.path(node.has(Side::Left) ? Side::Left : Side::Right));
        }
        break;
    }
}

} // namespace chrono_compare::foldermerge
