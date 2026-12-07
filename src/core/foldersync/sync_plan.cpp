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

#include "foldersync/sync_plan.h"

#include <utility>

// --- Version ------------------------------------------------------------
// sync_plan.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: An archive on one side goes as a file
// v0.0.15: Lines to decide on, and what is left alone
// v0.0.13: Initial release

namespace chrono_compare::foldersync {

using folders::FolderEntry;
using folders::FolderNode;
using folders::index;
using folders::ItemStatus;
using folders::ScanState;
using folders::Side;
using operations::Action;
using operations::ActionKind;

namespace {

constexpr qsizetype mostLeftAlone = 200; // for the log

Side otherSide(Side side)
{
    return side == Side::Left ? Side::Right : Side::Left;
}

QString absolutePath(const QString& base, const QByteArray& path)
{
    const QString relative = QString::fromUtf8(path);
    return base.endsWith(QLatin1Char('/')) ? base + relative : base + QLatin1Char('/') + relative;
}

// Nothing for a link that was followed: what is looked at then is not the link.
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

} // namespace

QList<Action> actionsFor(const SyncPrompt& prompt, SyncAction decision)
{
    QList<Action> actions;
    const auto add = [&](ActionKind kind, const SyncPrompt::Side& from, const SyncPrompt::Side& to) {
        Action action;
        action.kind = kind;
        action.source = from.path;
        action.relativePath = from.relativePath;
        action.withContents = false;
        if (!prompt.isFolder) {
            action.sourceAsSeen = from.version;
        }
        if (kind != ActionKind::Delete) {
            action.target = to.path;
            if (!prompt.isFolder) {
                action.targetAsSeen = to.version;
            }
        }
        actions.append(action);
    };
    switch (decision) {
    case SyncAction::LeaveAlone:
    case SyncAction::Prompt:
        break;
    case SyncAction::CopyToRight:
    case SyncAction::MoveToRight:
        add(decision == SyncAction::MoveToRight ? ActionKind::Move : ActionKind::Copy, prompt.left, prompt.right);
        break;
    case SyncAction::CopyToLeft:
    case SyncAction::MoveToLeft:
        add(decision == SyncAction::MoveToLeft ? ActionKind::Move : ActionKind::Copy, prompt.right, prompt.left);
        break;
    case SyncAction::DeleteLeft:
        add(ActionKind::Delete, prompt.left, prompt.right);
        break;
    case SyncAction::DeleteRight:
        add(ActionKind::Delete, prompt.right, prompt.left);
        break;
    case SyncAction::DeleteBoth:
        add(ActionKind::Delete, prompt.left, prompt.right);
        add(ActionKind::Delete, prompt.right, prompt.left);
        break;
    }
    return actions;
}

QByteArray pathOnSide(const FolderNode& node, Side side)
{
    if (node.parent == nullptr) {
        return {};
    }
    if (node.has(side)) {
        return node.pathOnDisk(side);
    }
    for (const Side other : folders::allSides) {
        if (const FolderEntry* entry = node.entry(other)) {
            if (!entry->flatFolder.isEmpty()) {
                return node.pathOnDisk(other);
            }
            const QByteArray folder = pathOnSide(*node.parent, side);
            return folder.isEmpty() ? entry->nameOnDisk() : folder + '/' + entry->nameOnDisk();
        }
    }
    return {};
}

bool isUsablePath(const QByteArray& path)
{
    return QString::fromUtf8(path).toUtf8() == path;
}

SyncPlan::SyncPlan(Options options)
    : m_options(std::move(options))
{
}

void SyncPlan::add(const FolderNode& node)
{
    Inside inside;
    addNode(node, inside);
}

void SyncPlan::addContents(const FolderNode& folder)
{
    addChildren(folder);
}

SyncPlan::Inside SyncPlan::addChildren(const FolderNode& folder)
{
    Inside inside;
    for (const auto& child : folder.children) {
        addNode(*child, inside);
    }
    if (inside.marks != SyncMarks{}) {
        m_marks.insert(&folder, inside.marks);
    }
    return inside;
}

void SyncPlan::addNode(const FolderNode& node, Inside& inside)
{
    if (m_options.takesPart && !m_options.takesPart(node)) {
        return;
    }
    inside.hasItems = true;
    const bool isOrphanArchive = node.isFolder && node.isOrphan() && node.anyEntry().isArchive;
    const bool usable = isUsablePath(node.pathOnDisk(Side::Left)) && isUsablePath(node.pathOnDisk(Side::Right));
    if (!usable || (node.isFolder && !isOrphanArchive && (node.isLoop || node.scanState != ScanState::Scanned))) {
        leaveAlone(node);
        return;
    }
    if (!node.isFolder || isOrphanArchive) {
        addFile(node, inside);
    } else if (node.isOrphan()) {
        addOrphanFolder(node, inside);
    } else {
        const Inside within = addChildren(node);
        inside.marks.copyToRight |= within.marks.copyToRight;
        inside.marks.copyToLeft |= within.marks.copyToLeft;
        inside.marks.deleteLeft |= within.marks.deleteLeft;
        inside.marks.deleteRight |= within.marks.deleteRight;
    }
}

SyncAction SyncPlan::decided(const FolderNode& node) const
{
    const ItemStatus status = node.status[m_options.ignoreUnimportant ? 1 : 0];
    if (status == ItemStatus::Unknown || status == ItemStatus::Error || node.isIgnored) {
        return SyncAction::LeaveAlone;
    }
    const std::optional<SyncAction> chosen = m_options.chosen ? m_options.chosen(node) : std::nullopt;
    const SyncAction action = chosen.value_or(m_options.rules.actionFor(status));
    return possibleActions(status).contains(action) ? action : SyncAction::LeaveAlone;
}

void SyncPlan::addFile(const FolderNode& node, Inside& inside)
{
    const ItemStatus status = node.status[m_options.ignoreUnimportant ? 1 : 0];
    if (status == ItemStatus::Unknown || status == ItemStatus::Error) {
        leaveAlone(node);
        return;
    }
    const SyncAction action = decided(node);
    if (action == SyncAction::LeaveAlone) {
        return;
    }
    m_actions.insert(&node, action);
    switch (action) {
    case SyncAction::LeaveAlone:
        break;
    case SyncAction::Prompt:
        addPrompt(node);
        break;
    case SyncAction::CopyToRight:
    case SyncAction::MoveToRight:
        ++m_totals.copiesToRight;
        m_totals.bytesToRight += node.entry(Side::Left)->size;
        inside.marks.copyToRight = true;
        inside.leftIsEmptied |= action == SyncAction::MoveToRight;
        addOperation(action == SyncAction::MoveToRight ? ActionKind::Move : ActionKind::Copy, node, Side::Left);
        break;
    case SyncAction::CopyToLeft:
    case SyncAction::MoveToLeft:
        ++m_totals.copiesToLeft;
        m_totals.bytesToLeft += node.entry(Side::Right)->size;
        inside.marks.copyToLeft = true;
        inside.rightIsEmptied |= action == SyncAction::MoveToLeft;
        addOperation(action == SyncAction::MoveToLeft ? ActionKind::Move : ActionKind::Copy, node, Side::Right);
        break;
    case SyncAction::DeleteLeft:
    case SyncAction::DeleteRight:
    case SyncAction::DeleteBoth:
        if (action != SyncAction::DeleteRight && node.has(Side::Left)) {
            ++m_totals.deletesLeft;
            inside.marks.deleteLeft = true;
            inside.leftIsEmptied = true;
            addOperation(ActionKind::Delete, node, Side::Left);
        }
        if (action != SyncAction::DeleteLeft && node.has(Side::Right)) {
            ++m_totals.deletesRight;
            inside.marks.deleteRight = true;
            inside.rightIsEmptied = true;
            addOperation(ActionKind::Delete, node, Side::Right);
        }
        break;
    }
}

// The folder goes along with what is in it; an empty one by itself.
void SyncPlan::addOrphanFolder(const FolderNode& folder, Inside& inside)
{
    const bool isLeft = folder.has(Side::Left);
    const Side from = isLeft ? Side::Left : Side::Right;
    const SyncAction action = decided(folder);
    // What a followed link leads to is not the synchronization's to take away.
    if (folder.entry(from)->isLink && action != SyncAction::CopyToRight && action != SyncAction::CopyToLeft
        && action != SyncAction::LeaveAlone && action != SyncAction::Prompt) {
        leaveAlone(folder);
        return;
    }
    const qsizetype place = m_operations.size();
    const Inside within = addChildren(folder);
    const bool emptyTakesPart = !within.hasItems && m_options.syncEmptyFolders;
    const bool copied = isLeft ? within.marks.copyToRight : within.marks.copyToLeft;
    const bool emptied = isLeft ? within.leftIsEmptied : within.rightIsEmptied;
    inside.marks.copyToRight |= within.marks.copyToRight;
    inside.marks.copyToLeft |= within.marks.copyToLeft;
    inside.marks.deleteLeft |= within.marks.deleteLeft;
    inside.marks.deleteRight |= within.marks.deleteRight;
    inside.leftIsEmptied |= within.leftIsEmptied;
    inside.rightIsEmptied |= within.rightIsEmptied;

    const bool copies = action == SyncAction::CopyToRight || action == SyncAction::CopyToLeft;
    const bool moves = action == SyncAction::MoveToRight || action == SyncAction::MoveToLeft;
    const bool deletes = action == SyncAction::DeleteLeft || action == SyncAction::DeleteRight;
    if (action == SyncAction::Prompt && emptyTakesPart) {
        m_actions.insert(&folder, action);
        addPrompt(folder);
    }
    if ((copies || moves) && (copied || emptyTakesPart)) {
        ++(isLeft ? m_totals.foldersToRight : m_totals.foldersToLeft);
        (isLeft ? inside.marks.copyToRight : inside.marks.copyToLeft) = true;
        m_actions.insert(&folder, action);
        addOperation(moves ? ActionKind::Move : ActionKind::Copy, folder, from);
        // Made before what is put in it.
        if (m_operations.size() > place + 1) {
            m_operations.move(m_operations.size() - 1, place);
        }
    } else if (deletes && (emptied || emptyTakesPart)) {
        ++(isLeft ? m_totals.foldersDeletedLeft : m_totals.foldersDeletedRight);
        (isLeft ? inside.marks.deleteLeft : inside.marks.deleteRight) = true;
        (isLeft ? inside.leftIsEmptied : inside.rightIsEmptied) = true;
        m_actions.insert(&folder, action);
        addOperation(ActionKind::Delete, folder, from);
    }
}

void SyncPlan::leaveAlone(const FolderNode& node)
{
    ++m_totals.uncompared;
    if (m_leftAlone.size() < mostLeftAlone) {
        const Side side = node.has(Side::Left) ? Side::Left : Side::Right;
        m_leftAlone.append(absolutePath(side == Side::Left ? m_options.leftFolder : m_options.rightFolder,
                                        node.pathOnDisk(side)));
    }
}

SyncPrompt SyncPlan::seen(const FolderNode& node) const
{
    SyncPrompt prompt;
    prompt.status = node.status[m_options.ignoreUnimportant ? 1 : 0];
    prompt.isFolder = node.isFolder;
    for (const Side side : {Side::Left, Side::Right}) {
        SyncPrompt::Side& seen = side == Side::Left ? prompt.left : prompt.right;
        const QByteArray path = pathOnSide(node, side);
        seen.path = absolutePath(side == Side::Left ? m_options.leftFolder : m_options.rightFolder, path);
        seen.relativePath = QString::fromUtf8(path);
        seen.version = versionOf(node, side);
        if (const FolderEntry* entry = node.entry(side)) {
            seen.exists = true;
            seen.size = entry->size;
            seen.modified = entry->modified;
        }
    }
    return prompt;
}

void SyncPlan::addPrompt(const FolderNode& node)
{
    ++m_totals.prompts;
    if (!m_options.leftFolder.isEmpty() && !m_options.rightFolder.isEmpty()) {
        m_prompts.append(seen(node));
    }
}

void SyncPlan::addOperation(ActionKind kind, const FolderNode& node, Side from)
{
    const QString& fromBase = from == Side::Left ? m_options.leftFolder : m_options.rightFolder;
    const QString& toBase = from == Side::Left ? m_options.rightFolder : m_options.leftFolder;
    if (fromBase.isEmpty() || toBase.isEmpty()) {
        return;
    }
    Action action;
    action.kind = kind;
    action.source = absolutePath(fromBase, pathOnSide(node, from));
    action.relativePath = QString::fromUtf8(pathOnSide(node, from));
    action.withContents = node.isFolder && node.anyEntry().isArchive; // the whole file
    if (!node.isFolder) {
        action.sourceAsSeen = versionOf(node, from);
    }
    if (kind != ActionKind::Delete) {
        action.target = absolutePath(toBase, pathOnSide(node, otherSide(from)));
        if (!node.isFolder) {
            action.targetAsSeen = versionOf(node, otherSide(from));
        }
    }
    m_operations.append(action);
}

} // namespace chrono_compare::foldersync
