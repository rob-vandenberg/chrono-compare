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

#include "folder_node.h"

// --- Version ------------------------------------------------------------
// folder_node.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: What is only listed has no contents to compare
// v0.0.13: Large folders are summed up faster
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

ItemStatus quickStatus(const QuickResult &quick)
{
    if (quick.same)
        return ItemStatus::Same;
    if (quick.newer < 0)
        return ItemStatus::LeftNewer;
    return quick.newer > 0 ? ItemStatus::RightNewer : ItemStatus::Different;
}

ItemStatus pairStatus(const FolderNode &node, Pair pair, const ComparisonSettings &settings, bool ignoreUnimportant)
{
    const QuickResult &quick = node.quick[index(pair)];
    const ItemStatus byQuickTests = quickStatus(quick);
    const bool contentsDecide = settings.overrideQuickTests || quick.same;
    switch (node.contents[index(pair)]) {
    case ContentResult::Error:
        return ItemStatus::Error;
    case ContentResult::BinarySame:
    case ContentResult::RulesSame:
        return contentsDecide ? ItemStatus::Same : byQuickTests;
    case ContentResult::Unimportant:
        if (ignoreUnimportant && contentsDecide)
            return ItemStatus::Same;
        return quick.same ? ItemStatus::Different : byQuickTests;
    case ContentResult::Important:
    case ContentResult::BinaryDifferent:
        return quick.same ? ItemStatus::Different : byQuickTests;
    case ContentResult::NotCompared:
    case ContentResult::Cancelled:
        break;
    }
    // Nothing is called the same while its contents are still to be compared.
    const bool undecided = quick.same && needsContents(quick, settings)
        && node.canCompareContents(pair, settings.contentMethod);
    return undecided ? ItemStatus::Unknown : byQuickTests;
}

enum class Equality { Same, Different, Unknown, Error };

Equality equality(const FolderNode &node, Pair pair, const ComparisonSettings &settings, bool ignoreUnimportant)
{
    const bool first = node.has(firstSide(pair));
    const bool second = node.has(secondSide(pair));
    if (first != second)
        return Equality::Different;
    if (!first || node.isFolder)
        return Equality::Same;
    switch (pairStatus(node, pair, settings, ignoreUnimportant)) {
    case ItemStatus::Same:
        return Equality::Same;
    case ItemStatus::Unknown:
        return Equality::Unknown;
    case ItemStatus::Error:
        return Equality::Error;
    default:
        return Equality::Different;
    }
}

ItemStatus mergeStatus(const FolderNode &node, const ComparisonSettings &settings, bool ignoreUnimportant)
{
    const Equality sides = equality(node, Pair::LeftRight, settings, ignoreUnimportant);
    if (!node.hasCenterSide) {
        if (!node.has(Side::Right))
            return ItemStatus::LeftAdd;
        if (!node.has(Side::Left))
            return ItemStatus::RightAdd;
        switch (sides) {
        case Equality::Same:
            return ItemStatus::Unchanged;
        case Equality::Unknown:
            return ItemStatus::Unknown;
        case Equality::Error:
            return ItemStatus::Error;
        case Equality::Different:
            return node.canMerge.value_or(false) ? ItemStatus::MergeableChange : ItemStatus::Conflict;
        }
    }
    const Equality left = equality(node, Pair::CenterLeft, settings, ignoreUnimportant);
    const Equality right = equality(node, Pair::CenterRight, settings, ignoreUnimportant);
    for (const Equality result : {sides, left, right}) {
        if (result == Equality::Error)
            return ItemStatus::Error;
    }
    if (left == Equality::Unknown || right == Equality::Unknown)
        return ItemStatus::Unknown;
    if (left == Equality::Same && right == Equality::Same)
        return ItemStatus::Unchanged;
    if (right == Equality::Same) {
        if (!node.has(Side::Left))
            return ItemStatus::LeftDelete;
        return node.has(Side::Center) ? ItemStatus::LeftChange : ItemStatus::LeftAdd;
    }
    if (left == Equality::Same) {
        if (!node.has(Side::Right))
            return ItemStatus::RightDelete;
        return node.has(Side::Center) ? ItemStatus::RightChange : ItemStatus::RightAdd;
    }
    if (sides == Equality::Unknown)
        return ItemStatus::Unknown;
    if (sides == Equality::Same)
        return ItemStatus::SameChange;
    const bool allThere = node.sidesPresent() == 3;
    return allThere && node.canMerge.value_or(false) ? ItemStatus::MergeableChange : ItemStatus::Conflict;
}

ItemStatus statusOf(const FolderNode &node, const ComparisonSettings &settings, bool ignoreUnimportant)
{
    for (const Side side : allSides) {
        if (node.has(side) && !node.entry(side)->error.isEmpty())
            return ItemStatus::Error;
    }
    if (node.isFolder && node.scanState == ScanState::Failed)
        return ItemStatus::Error;
    if (node.otherSideUncertain)
        return ItemStatus::Unknown;
    if (node.isMerge) {
        const ItemStatus status = mergeStatus(node, settings, ignoreUnimportant);
        return node.isIgnored && status != ItemStatus::Error ? ItemStatus::Unchanged : status;
    }
    if (node.isIgnored)
        return ItemStatus::Same;
    if (!node.has(Side::Right))
        return ItemStatus::LeftOrphan;
    if (!node.has(Side::Left))
        return ItemStatus::RightOrphan;
    if (!node.isFolder)
        return pairStatus(node, Pair::LeftRight, settings, ignoreUnimportant);
    return ItemStatus::Same;
}

} // namespace

const FolderEntry &FolderNode::anyEntry() const
{
    for (const auto &entry : entries) {
        if (entry)
            return *entry;
    }
    static const FolderEntry none;
    return none;
}

int FolderNode::sidesPresent() const
{
    int count = 0;
    for (const auto &entry : entries)
        count += entry ? 1 : 0;
    return count;
}

bool FolderNode::isExcluded() const
{
    for (const Side side : allSides) {
        if (has(side) && filters[index(side)] != FilterState::Excluded)
            return false;
    }
    return sidesPresent() > 0;
}

bool FolderNode::isExcludedOnlyOn(Side side) const
{
    return has(side) && filters[index(side)] == FilterState::Excluded && !isExcluded();
}

QByteArray FolderNode::pathOnDisk(Side side) const
{
    if (!parent)
        return {};
    if (!has(side))
        return parent->pathOnDisk(side);
    const QByteArray folder = entry(side)->flatFolder.isEmpty() ? parent->pathOnDisk(side) : entry(side)->flatFolder;
    return folder.isEmpty() ? entry(side)->nameOnDisk() : folder + '/' + entry(side)->nameOnDisk();
}

QString FolderNode::path(Side side) const
{
    return QString::fromUtf8(pathOnDisk(side));
}

QString FolderNode::folderPath(Side side) const
{
    if (!parent)
        return {};
    if (has(side) && !entry(side)->flatFolder.isEmpty())
        return QString::fromUtf8(entry(side)->flatFolder);
    return parent->path(side);
}

bool FolderNode::canCompareContents(Pair pair) const
{
    const FolderEntry *first = entry(firstSide(pair));
    const FolderEntry *second = entry(secondSide(pair));
    return first && second && first->type == second->type
           && (first->type == EntryType::File || first->type == EntryType::SymbolicLink) && first->error.isEmpty()
           && second->error.isEmpty();
}

bool FolderNode::canCompareContents(Pair pair, ContentMethod method) const
{
    if (!canCompareContents(pair))
        return false;
    for (const Side side : {firstSide(pair), secondSide(pair)}) {
        const FolderEntry *one = entry(side);
        if (!one->hasContents && (method != ContentMethod::Crc || !one->crc))
            return false;
    }
    return true;
}

void updateStatus(FolderNode *node, const ComparisonSettings &settings)
{
    node->status = {statusOf(*node, settings, false), statusOf(*node, settings, true)};
}

FolderSummary contribution(const FolderNode &node)
{
    FolderSummary result;
    if (!node.isFolder) {
        if (node.isExcluded()) {
            result.excludedFiles = 1;
            return result;
        }
        for (std::size_t i = 0; i < result.files.size(); ++i)
            result.files[i][index(node.status[i])] = 1;
        for (const Side side : allSides) {
            if (node.has(side)) {
                result.bytes[index(side)] = node.entry(side)->size;
                result.fileCount[index(side)] = 1;
            }
        }
        result.errors = node.status[0] == ItemStatus::Error ? 1 : 0;
        return result;
    }
    if (node.isExcluded())
        return result;
    result = *node.summary;
    const bool scanned = node.scanState == ScanState::Scanned;
    const bool failed = node.scanState == ScanState::Failed;
    for (const Side side : allSides) {
        if (node.has(side)) {
            ++result.folderCount[index(side)];
            result.unscanned[index(side)] += scanned ? 0 : 1;
        }
    }
    const bool passedOnly = [&node] {
        for (const Side side : allSides) {
            if (node.has(side) && node.filters[index(side)] == FilterState::Included)
                return false;
        }
        return true;
    }();
    const ItemStatus status = node.status[0];
    const bool isEqual = status == ItemStatus::Same || status == ItemStatus::Unchanged;
    if (!passedOnly && (!isEqual || (scanned && node.children.empty())))
        ++result.folders[index(status)];
    if (!scanned && !failed) {
        if (node.isOrphan())
            ++result.unscannedOrphans;
        else
            ++result.pending;
    }
    result.errors += failed ? 1 : 0;
    return result;
}

void recalculateSummary(FolderNode *folder)
{
    FolderSummary summary;
    for (const auto &child : folder->children) {
        // Files are most of it, and add little.
        if (child->isFolder) {
            summary.add(contribution(*child));
            continue;
        }
        if (child->isExcluded()) {
            ++summary.excludedFiles;
            continue;
        }
        for (std::size_t i = 0; i < summary.files.size(); ++i)
            ++summary.files[i][index(child->status[i])];
        for (const Side side : allSides) {
            if (child->has(side)) {
                summary.bytes[index(side)] += child->entry(side)->size;
                ++summary.fileCount[index(side)];
            }
        }
        summary.errors += child->status[0] == ItemStatus::Error ? 1 : 0;
    }
    *folder->summary = summary;
}

void changeAncestors(FolderNode *node, const FolderSummary &before, const FolderSummary &after)
{
    FolderSummary added = after;
    added.subtract(before);
    for (FolderNode *folder = node->parent; folder; folder = folder->parent) {
        // An excluded folder does not count for what lies above it.
        folder->summary->add(added);
        if (folder->isExcluded())
            return;
    }
}

} // namespace chrono_compare::folders
