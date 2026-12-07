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

#include "folder_scan.h"

#include "places/archive_types.h"

#include "folder_view.h"
#include "name_alignment.h"
#include "places/places.h"

#include <QCoreApplication>

#include <algorithm>

// --- Version ------------------------------------------------------------
// folder_scan.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives as folders
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

QString message(const FolderSource &source, const QByteArray &path, const QString &why)
{
    QString place = source.displayName();
    if (!path.isEmpty())
        place += QLatin1Char('/') + QString::fromUtf8(path);
    return QCoreApplication::translate("chrono_compare::folders", "%1: %2").arg(place, why);
}

QByteArray joined(const QByteArray &folder, const QByteArray &name)
{
    return folder.isEmpty() ? name : folder + '/' + name;
}

// The items of one side, ready to be lined up.
struct SideItems
{
    std::vector<FolderEntry> entries;
    std::vector<FilterState> filters;
    bool isWhole = true;
};

FilterState filterOf(const ScanSetup &setup, const FolderSource &source, const FolderEntry &entry,
                     const QByteArray &path, FilterState parent, const JobToken &token)
{
    const QString name = QString::fromUtf8(path);
    if (entry.isFolder())
        return setup.nameFilter.folderState(name, parent);
    const FilterState state = setup.nameFilter.fileState(name, parent);
    const bool excluded = state != FilterState::Excluded && setup.otherFilters.excludes(entry, source, path, token);
    return excluded ? FilterState::Excluded : state;
}

std::vector<std::unique_ptr<FolderNode>> makeNodes(const ScanSetup &setup, PerSide<SideItems> *items,
                                                   const QString &folder, bool flat, const JobToken &token)
{
    AlignmentInput input;
    input.settings = setup.settings.comparison;
    input.overrides = setup.settings.alignmentOverrides;
    input.folder = folder;
    input.flat = flat;
    for (const Side side : allSides)
        input.entries[index(side)] = &(*items)[index(side)].entries;
    const std::vector<AlignedLine> lines = alignNames(input);

    std::vector<std::unique_ptr<FolderNode>> nodes;
    nodes.reserve(lines.size());
    for (const AlignedLine &line : lines) {
        if (token.isCancelled())
            break;
        auto node = std::make_unique<FolderNode>();
        node->isMerge = setup.isMerge;
        node->hasCenterSide = setup.sources[index(Side::Center)] != nullptr;
        for (const Side side : allSides) {
            SideItems &from = (*items)[index(side)];
            const int at = line[index(side)];
            if (at < 0) {
                node->otherSideUncertain = node->otherSideUncertain || !from.isWhole;
                continue;
            }
            node->entries[index(side)] =
                std::make_unique<FolderEntry>(std::move(from.entries[static_cast<std::size_t>(at)]));
            node->filters[index(side)] = from.filters[static_cast<std::size_t>(at)];
            node->isFolder = node->entry(side)->isFolder();
            node->isSortedAsFile = node->isFolder && node->entry(side)->isArchive
                                   && setup.settings.handling.archives != ArchiveHandling::AsFolders;
        }
        if (node->isFolder) {
            node->summary = std::make_unique<FolderSummary>();
        } else {
            for (const Pair pair : allPairs) {
                const FolderEntry *first = node->entry(firstSide(pair));
                const FolderEntry *second = node->entry(secondSide(pair));
                if (first && second)
                    node->quick[index(pair)] = quickTests(*first, *second, setup.settings.comparison);
            }
        }
        updateStatus(node.get(), setup.settings.comparison);
        nodes.push_back(std::move(node));
    }
    std::stable_sort(nodes.begin(), nodes.end(), [](const auto &first, const auto &second) {
        return comesBefore(*first, *second, SortOrder{});
    });
    return nodes;
}

// Says which files can be opened as folders, and makes those that are opened folders.
void markArchives(std::vector<FolderEntry> *entries, const QByteArray &folder, ArchiveHandling handling,
                  const QSet<QByteArray> &opened)
{
    if (handling == ArchiveHandling::AsFiles)
        return;
    const std::shared_ptr<const places::ArchiveTypes> types = places::ArchiveTypes::current();
    for (FolderEntry &entry : *entries) {
        if (entry.type != EntryType::File || !entry.error.isEmpty() || !types->typeOf(entry.name))
            continue;
        entry.isArchive = true;
        if (handling == ArchiveHandling::AsFolders || opened.contains(joined(folder, entry.nameOnDisk())))
            entry.type = EntryType::Folder;
    }
}

// Reads everything below one base folder.
SideItems walk(const ScanSetup &setup, Side side, ScanOutcome *outcome, const JobToken &token)
{
    struct Folder
    {
        QByteArray path;
        FilterState filter;
        std::vector<FolderIdentity> ancestors;
    };

    SideItems items;
    const FolderSource &source = *setup.sources[index(side)];
    const places::JobScope scope([&token] { return token.isCancelled(); });
    std::vector<Folder> folders{{QByteArray(), FilterState::Included, {}}};
    while (!folders.empty() && token.mayContinue()) {
        const Folder folder = std::move(folders.back());
        folders.pop_back();
        FolderListing listing = source.list(folder.path, setup.settings.handling.followLinks, token);
        if (!listing.error.isEmpty()) {
            if (folder.path.isEmpty())
                outcome->errors[index(side)] = listing.error;
            outcome->messages.append(message(source, folder.path, listing.error));
            items.isWhole = false;
            continue;
        }
        markArchives(&listing.entries, folder.path, setup.settings.handling.archives, {});
        std::vector<FolderIdentity> ancestors = folder.ancestors;
        if (listing.identity.isKnown())
            ancestors.push_back(listing.identity);
        for (FolderEntry &entry : listing.entries) {
            const QByteArray path = joined(folder.path, entry.nameOnDisk());
            const FilterState state = filterOf(setup, source, entry, path, folder.filter, token);
            if (!entry.isFolder()) {
                entry.flatFolder = folder.path;
                items.entries.push_back(std::move(entry));
                items.filters.push_back(state);
                continue;
            }
            const bool loop = std::find(ancestors.begin(), ancestors.end(), entry.identity) != ancestors.end();
            if (state != FilterState::Excluded && !(entry.identity.isKnown() && loop))
                folders.push_back({path, state, ancestors});
        }
    }
    return items;
}

} // namespace

ScanSetup::ScanSetup(PerSide<std::shared_ptr<const FolderSource>> fromSources, const FolderSettings &fromSettings,
                     bool forMerge)
    : sources(std::move(fromSources))
    , settings(fromSettings)
    , nameFilter(fromSettings.nameFilter)
    , otherFilters(fromSettings.otherFilters, QDateTime::currentDateTime())
    , isMerge(forMerge)
{
}

bool ScanOutcome::failed() const
{
    for (const QString &error : errors) {
        if (!error.isEmpty())
            return true;
    }
    return false;
}

ScanOutcome scanFolder(const ScanSetup &setup, const ScanRequest &request, const JobToken &token)
{
    ScanOutcome outcome;
    PerSide<SideItems> items;
    for (const Side side : allSides) {
        if (!request.present[index(side)])
            continue;
        const FolderSource &source = *setup.sources[index(side)];
        const QByteArray &folder = request.paths[index(side)];
        FolderListing listing = source.list(folder, setup.settings.handling.followLinks, token);
        outcome.identities[index(side)] = listing.identity;
        outcome.errors[index(side)] = listing.error;
        if (!listing.error.isEmpty())
            outcome.messages.append(message(source, folder, listing.error));
        SideItems &into = items[index(side)];
        into.entries = std::move(listing.entries);
        markArchives(&into.entries, folder, setup.settings.handling.archives, request.openedArchives[index(side)]);
        for (const FolderEntry &entry : into.entries) {
            const QByteArray path = joined(folder, entry.nameOnDisk());
            into.filters.push_back(
                filterOf(setup, source, entry, path, request.filters[index(side)], token));
            if (!entry.error.isEmpty())
                outcome.messages.append(message(source, path, entry.error));
        }
    }
    // One side alone would make orphans of items that may well be on the side that could not be read.
    if (outcome.failed())
        return outcome;

    outcome.children = makeNodes(setup, &items, QString::fromUtf8(request.paths[index(Side::Left)]), false, token);
    for (const auto &node : outcome.children) {
        for (const Side side : allSides) {
            if (!node->isFolder || !node->has(side) || !node->entry(side)->identity.isKnown())
                continue;
            const FolderIdentity identity = node->entry(side)->identity;
            const std::vector<FolderIdentity> &ancestors = request.ancestors[index(side)];
            if (identity != outcome.identities[index(side)]
                && std::find(ancestors.begin(), ancestors.end(), identity) == ancestors.end())
                continue;
            node->isLoop = true;
            node->scanState = ScanState::Failed;
            node->errors[index(side)] = QCoreApplication::translate(
                "chrono_compare::folders", "The symbolic link leads back to a folder it lies in");
            updateStatus(node.get(), setup.settings.comparison);
        }
    }
    return outcome;
}

ScanOutcome scanFlat(const ScanSetup &setup, const JobToken &token)
{
    ScanOutcome outcome;
    PerSide<SideItems> items;
    for (const Side side : allSides) {
        if (setup.sources[index(side)])
            items[index(side)] = walk(setup, side, &outcome, token);
    }
    if (!outcome.failed())
        outcome.children = makeNodes(setup, &items, QString(), true, token);
    return outcome;
}

} // namespace chrono_compare::folders
