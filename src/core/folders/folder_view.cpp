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

#include "folder_view.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// folder_view.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Archives among the files
// v0.0.13: Sorting without comparing names
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

constexpr StatusSet noAnswer{ItemStatus::Unknown, ItemStatus::Error};

constexpr StatusSet with(StatusSet set, StatusSet more)
{
    for (std::size_t i = 0; i < itemStatusCount; ++i) {
        if (more.contains(static_cast<ItemStatus>(i)))
            set.insert(static_cast<ItemStatus>(i));
    }
    return set;
}

std::size_t layer(const ViewSettings &view)
{
    return view.ignoreUnimportant ? 1 : 0;
}

ItemStatus shownStatus(ItemStatus status, const ViewSettings &view)
{
    return view.ignoreSameChanges && status == ItemStatus::SameChange ? ItemStatus::Unchanged : status;
}

bool passes(ItemStatus status, const ViewSettings &view)
{
    return view.statuses.contains(shownStatus(status, view));
}

bool anyPasses(const StatusCounts &counts, const ViewSettings &view)
{
    for (std::size_t i = 0; i < itemStatusCount; ++i) {
        if (counts[i] > 0 && passes(static_cast<ItemStatus>(i), view))
            return true;
    }
    return false;
}

// A folder's own status, when it has one that its contents do not give it.
bool folderItselfPasses(const FolderNode &folder, const ViewSettings &view)
{
    const ItemStatus status = folder.status[layer(view)];
    const bool isEqual = status == ItemStatus::Same || status == ItemStatus::Unchanged;
    const bool isEmpty = folder.scanState == ScanState::Scanned && folder.children.empty();
    return (!isEqual || isEmpty) && passes(status, view);
}

bool folderIsShown(const FolderNode &folder, const ViewSettings &view)
{
    const FolderSummary &summary = *folder.summary;
    const bool failed = folder.scanState == ScanState::Failed;
    const bool notScanned = folder.scanState != ScanState::Scanned && !failed;
    const bool holdsShown = anyPasses(summary.files[layer(view)], view) || summary.pending > 0
                            || (summary.unscannedOrphans > 0 && anyPasses(summary.folders, view));
    const bool ownContentUnknown = notScanned && (!folder.isOrphan() || folderItselfPasses(folder, view));
    if (failed && passes(ItemStatus::Error, view))
        return true;
    bool included = false;
    for (const Side side : allSides)
        included = included || (folder.has(side) && folder.filters[index(side)] == FilterState::Included);
    if (!included)
        return holdsShown;
    switch (view.structure) {
    case FolderStructure::AlwaysShowFolders:
        return true;
    case FolderStructure::FilesAndStructure:
        return view.statuses.isAll() || holdsShown || ownContentUnknown || folderItselfPasses(folder, view)
               || anyPasses(summary.folders, view);
    case FolderStructure::OnlyFiles:
    case FolderStructure::IgnoreStructure:
        return holdsShown || ownContentUnknown;
    }
    return true;
}

int compareNames(const QString &first, const QString &second)
{
    const int folded = first.compare(second, Qt::CaseInsensitive);
    return folded != 0 ? folded : first.compare(second);
}

QString extensionOf(const FolderEntry &entry)
{
    const qsizetype period = entry.name.lastIndexOf(QLatin1Char('.'));
    return entry.isFolder() || period <= 0 ? QString() : entry.name.mid(period + 1);
}

template<typename Number>
int compareNumbers(Number first, Number second)
{
    return first < second ? -1 : (second < first ? 1 : 0);
}

int compareColumn(const FolderNode &first, const FolderNode &second, const FolderEntry &a, const FolderEntry &b,
                  const SortOrder &order)
{
    switch (order.column) {
    case Column::Name:
        return compareNames(a.name, b.name);
    case Column::Extension:
        return compareNames(extensionOf(a), extensionOf(b));
    case Column::Size:
        return compareNumbers(first.isFolder ? first.summary->bytes[index(order.side)] : a.size,
                              second.isFolder ? second.summary->bytes[index(order.side)] : b.size);
    case Column::Crc:
        return compareNumbers(a.crc, b.crc);
    case Column::Modified:
        return compareNumbers(a.modified, b.modified);
    case Column::Attributes:
        return compareNumbers(a.mode, b.mode);
    case Column::Owner:
        return compareNames(a.owner, b.owner);
    case Column::Group:
        return compareNames(a.group, b.group);
    }
    return 0;
}

void addTo(SideStatistics *side, const FolderNode &node, Side which, const ViewSettings &view)
{
    const std::size_t status = index(shownStatus(node.status[layer(view)], view));
    if (node.isFolder) {
        ++side->folders;
        ++side->foldersByStatus[status];
        return;
    }
    ++side->files;
    ++side->filesByStatus[status];
    side->bytes += node.entry(which)->size;
    side->bytesByStatus[status] += node.entry(which)->size;
}

} // namespace

StatusSet statusesOf(DisplayFilter filter)
{
    constexpr StatusSet differing{ItemStatus::LeftNewer, ItemStatus::RightNewer, ItemStatus::Different};
    constexpr StatusSet orphans{ItemStatus::LeftOrphan, ItemStatus::RightOrphan};
    switch (filter) {
    case DisplayFilter::All:
        return StatusSet::all();
    case DisplayFilter::Differences:
        return with(with(differing, orphans), noAnswer);
    case DisplayFilter::Same:
        return {ItemStatus::Same};
    case DisplayFilter::NoOrphans:
        return with(with(differing, {ItemStatus::Same}), noAnswer);
    case DisplayFilter::DifferencesNoOrphans:
        return with(differing, noAnswer);
    case DisplayFilter::Orphans:
        return orphans;
    case DisplayFilter::LeftNewer:
        return {ItemStatus::LeftNewer};
    case DisplayFilter::RightNewer:
        return {ItemStatus::RightNewer};
    case DisplayFilter::LeftNewerAndOrphans:
        return {ItemStatus::LeftNewer, ItemStatus::LeftOrphan};
    case DisplayFilter::RightNewerAndOrphans:
        return {ItemStatus::RightNewer, ItemStatus::RightOrphan};
    case DisplayFilter::LeftOrphans:
        return {ItemStatus::LeftOrphan};
    case DisplayFilter::RightOrphans:
        return {ItemStatus::RightOrphan};
    case DisplayFilter::None:
        break;
    }
    return {};
}

StatusSet statusesOf(MergeDisplayFilter filter)
{
    constexpr StatusSet leftChanges{ItemStatus::LeftAdd, ItemStatus::LeftDelete, ItemStatus::LeftChange};
    constexpr StatusSet rightChanges{ItemStatus::RightAdd, ItemStatus::RightDelete, ItemStatus::RightChange};
    constexpr StatusSet mergeable{ItemStatus::SameChange, ItemStatus::MergeableChange};
    switch (filter) {
    case MergeDisplayFilter::All:
        return StatusSet::all();
    case MergeDisplayFilter::Changes:
        return with(with(with(with(leftChanges, rightChanges), mergeable), {ItemStatus::Conflict}), noAnswer);
    case MergeDisplayFilter::Conflicts:
        return with({ItemStatus::Conflict}, noAnswer);
    case MergeDisplayFilter::LeftChanges:
        return leftChanges;
    case MergeDisplayFilter::RightChanges:
        return rightChanges;
    case MergeDisplayFilter::Mergeable:
        return mergeable;
    case MergeDisplayFilter::Unchanged:
        return {ItemStatus::Unchanged};
    case MergeDisplayFilter::None:
        break;
    }
    return {};
}

bool isShown(const FolderNode &node, const ViewSettings &view)
{
    if (view.suppressFilters)
        return true;
    if (node.isExcluded())
        return false;
    return node.isFolder ? folderIsShown(node, view) : passes(node.status[layer(view)], view);
}

namespace {

bool isAmongFolders(const FolderNode &node)
{
    return node.isFolder && !node.isSortedAsFile;
}

// Less than 0: the first comes first by the sort column.
int compareBySortColumn(const FolderNode &first, const FolderNode &second, const SortOrder &order)
{
    if (isAmongFolders(first) != isAmongFolders(second))
        return isAmongFolders(first) ? -1 : 1;
    const FolderEntry *a = first.entry(order.side);
    const FolderEntry *b = second.entry(order.side);
    // A line without an item on that side keeps its place among the names, and comes last in the other columns.
    if (order.column == Column::Name) {
        a = a ? a : &first.anyEntry();
        b = b ? b : &second.anyEntry();
    } else if ((a == nullptr) != (b == nullptr)) {
        return a != nullptr ? -1 : 1;
    }
    if (!a || !b)
        return 0;
    const int result = compareColumn(first, second, *a, *b, order);
    return order.descending ? -result : result;
}

} // namespace

bool columnPutsBefore(const FolderNode &first, const FolderNode &second, const SortOrder &order)
{
    return compareBySortColumn(first, second, order) < 0;
}

bool comesBefore(const FolderNode &first, const FolderNode &second, const SortOrder &order)
{
    const int result = compareBySortColumn(first, second, order);
    return result != 0 ? result < 0 : compareNames(first.anyEntry().name, second.anyEntry().name) < 0;
}

void sortChildren(std::vector<const FolderNode *> *children, const SortOrder &order)
{
    const bool isNumber = order.column == Column::Size || order.column == Column::Crc
                          || order.column == Column::Modified || order.column == Column::Attributes;
    if (!isNumber) {
        std::stable_sort(children->begin(), children->end(), [&order](const FolderNode *first, const FolderNode *second) {
            return columnPutsBefore(*first, *second, order);
        });
        return;
    }
    // The numbers side by side: looking them up again in every comparison is most of the time of a large folder.
    struct Key
    {
        int group = 0; // folders, files; without an item on the side last
        qint64 number = 0;
        const FolderNode *node = nullptr;
    };
    std::vector<Key> keys;
    keys.reserve(children->size());
    for (const FolderNode *node : *children) {
        Key key{isAmongFolders(*node) ? 0 : 2, 0, node};
        if (const FolderEntry *entry = node->entry(order.side)) {
            if (order.column == Column::Size)
                key.number = node->isFolder ? node->summary->bytes[index(order.side)] : entry->size;
            else if (order.column == Column::Crc)
                key.number = entry->crc ? qint64(*entry->crc) : -1;
            else if (order.column == Column::Modified)
                key.number = entry->modified;
            else
                key.number = entry->mode;
            key.number = order.descending ? -key.number : key.number;
        } else {
            ++key.group;
        }
        keys.push_back(key);
    }
    std::stable_sort(keys.begin(), keys.end(), [](const Key &first, const Key &second) {
        return first.group != second.group ? first.group < second.group : first.number < second.number;
    });
    for (std::size_t i = 0; i < keys.size(); ++i)
        (*children)[i] = keys[i].node;
}

std::vector<const FolderNode *> shownChildren(const FolderNode &folder, const ViewSettings &view)
{
    std::vector<const FolderNode *> result;
    for (const auto &child : folder.children) {
        if (isShown(*child, view))
            result.push_back(child.get());
    }
    if (view.sort == SortOrder{})
        return result; // the order they are kept in
    sortChildren(&result, view.sort);
    return result;
}

FolderColors folderColors(const FolderNode &folder, Side side, const ViewSettings &view)
{
    FolderColors colors;
    const FolderSummary &summary = *folder.summary;
    const StatusCounts &files = summary.files[layer(view)];
    const auto has = [&](ItemStatus status) {
        const ItemStatus own = shownStatus(folder.status[layer(view)], view);
        const bool ownIsEqual = own == ItemStatus::Same || own == ItemStatus::Unchanged;
        const bool emptyOnBoth = folder.scanState == ScanState::Scanned && folder.children.empty();
        std::size_t count = files[index(status)] + summary.folders[index(status)];
        if (status == ItemStatus::Unchanged && view.ignoreSameChanges)
            count += files[index(ItemStatus::SameChange)] + summary.folders[index(ItemStatus::SameChange)];
        if (status == ItemStatus::SameChange && view.ignoreSameChanges)
            count = 0;
        return count > 0 || (own == status && (!ownIsEqual || emptyOnBoth));
    };
    const ItemStatus newerHere = side == Side::Left ? ItemStatus::LeftNewer : ItemStatus::RightNewer;
    const ItemStatus olderHere = side == Side::Left ? ItemStatus::RightNewer : ItemStatus::LeftNewer;
    const ItemStatus orphanHere = side == Side::Left ? ItemStatus::LeftOrphan : ItemStatus::RightOrphan;
    colors.same = has(ItemStatus::Same) || has(ItemStatus::Unchanged);
    colors.newerOrDifferent = has(newerHere) || has(ItemStatus::Different);
    colors.older = has(olderHere);
    colors.orphan = has(orphanHere);
    colors.unknown = has(ItemStatus::Unknown);
    colors.leftChange = has(ItemStatus::LeftAdd) || has(ItemStatus::LeftDelete) || has(ItemStatus::LeftChange);
    colors.rightChange = has(ItemStatus::RightAdd) || has(ItemStatus::RightDelete) || has(ItemStatus::RightChange);
    colors.mergeable = has(ItemStatus::SameChange) || has(ItemStatus::MergeableChange);
    colors.conflict = has(ItemStatus::Conflict);
    colors.notScanned = folder.scanState == ScanState::NotScanned && !folder.isOrphan();
    colors.waiting = folder.scanState == ScanState::Waiting || summary.pending > 0;
    colors.error = folder.scanState == ScanState::Failed && !folder.errors[index(side)].isEmpty();
    return colors;
}

FolderStatistics statistics(const FolderNode &root, const ViewSettings &view)
{
    FolderStatistics result;
    std::vector<const FolderNode *> folders{&root};
    while (!folders.empty()) {
        const FolderNode *folder = folders.back();
        folders.pop_back();
        for (const auto &child : folder->children) {
            if (child->isExcluded())
                continue;
            for (const Side side : allSides) {
                if (child->has(side))
                    addTo(&result.sides[index(side)], *child, side, view);
            }
            if (child->isFolder)
                folders.push_back(child.get());
            else if (child->status[0] != child->status[1])
                ++result.unimportant;
        }
    }
    const FolderSummary &summary = *root.summary;
    result.excludedFiles = summary.excludedFiles;
    result.errors = summary.errors + (root.scanState == ScanState::Failed ? 1 : 0);
    result.isWhole = root.scanState == ScanState::Scanned && summary.pending == 0 && summary.unscannedOrphans == 0;
    return result;
}

SideStatistics shownFiles(const FolderNode &folder, Side side, const ViewSettings &view)
{
    SideStatistics result;
    for (const auto &child : folder.children) {
        if (!child->isFolder && child->has(side) && isShown(*child, view))
            addTo(&result, *child, side, view);
    }
    return result;
}

} // namespace chrono_compare::folders
