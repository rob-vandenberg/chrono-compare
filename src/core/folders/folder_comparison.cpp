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

#include "folder_comparison.h"

// --- Version ------------------------------------------------------------
// folder_comparison.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Archives opened as folders
// v0.0.13: One folder read again without its subfolders
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

constexpr int scansAtATime = 4;

// The tree belongs to the comparison; the windows hold it read-only.
FolderNode *own(const FolderNode *node)
{
    return const_cast<FolderNode *>(node);
}

template<typename Function>
void forEachInside(FolderNode *node, const Function &function)
{
    std::vector<FolderNode *> nodes{node};
    while (!nodes.empty()) {
        FolderNode *next = nodes.back();
        nodes.pop_back();
        function(next);
        for (const auto &child : next->children)
            nodes.push_back(child.get());
    }
}

// What makes a line the same line after the folder was read again.
QByteArray lineKey(const FolderNode &node)
{
    QByteArray key(node.isFolder ? "d" : "f");
    for (const Side side : allSides) {
        key += '\0';
        if (node.has(side))
            key += node.entry(side)->flatFolder + '/' + node.entry(side)->nameOnDisk();
    }
    return key;
}

bool isSameLine(const FolderNode &first, const FolderNode &second)
{
    if (first.isFolder != second.isFolder)
        return false;
    for (const Side side : allSides) {
        const FolderEntry *a = first.entry(side);
        const FolderEntry *b = second.entry(side);
        if ((a == nullptr) != (b == nullptr)
            || (a && (a->name != b->name || a->rawName != b->rawName || a->flatFolder != b->flatFolder)))
            return false;
    }
    return true;
}

bool isFlat(const FolderSettings &settings)
{
    return settings.view.structure == FolderStructure::IgnoreStructure;
}

} // namespace

FolderComparison::FolderComparison(Kind kind, QObject *parent)
    : QObject(parent)
    , kind_(kind)
    , scanJobs_(scansAtATime)
    , contentQueue_([this](FolderNode *node, const ContentQueue::Result &result) { receiveContents(node, result); },
                    nullptr)
{
    connect(&contentQueue_, &ContentQueue::countChanged, this,
            [this] { emit comparisonsLeftChanged(contentQueue_.count()); });
}

FolderComparison::~FolderComparison() = default;

void FolderComparison::setRulesComparer(std::shared_ptr<const RulesComparer> rules)
{
    contentQueue_.setRules(std::move(rules));
}

void FolderComparison::start(std::shared_ptr<const FolderSource> left, std::shared_ptr<const FolderSource> right,
                             std::shared_ptr<const FolderSource> center, const FolderSettings &settings)
{
    emit aboutToReset();
    scanJobs_.cancelAll();
    scanQueue_.clear();
    contentQueue_.stop();
    settings_ = settings;
    openedArchives_ = {};
    sources_ = {std::move(left), std::move(right), std::move(center)};
    contentQueue_.setSources(sources_);
    setup_ = std::make_shared<ScanSetup>(sources_, settings_, kind_ == Kind::Merge);
    root_ = std::make_unique<FolderNode>();
    root_->isFolder = true;
    root_->isMerge = kind_ == Kind::Merge;
    root_->hasCenterSide = sources_[index(Side::Center)] != nullptr;
    root_->summary = std::make_unique<FolderSummary>();
    for (const Side side : allSides) {
        if (!sources_[index(side)])
            continue;
        root_->entries[index(side)] = std::make_unique<FolderEntry>();
        root_->entries[index(side)]->type = EntryType::Folder;
        root_->entries[index(side)]->name = sources_[index(side)]->displayName();
    }
    emit wasReset();
    queueScan(root_.get(), SubfolderScan::AsConfigured, true);
}

void FolderComparison::setSettings(const FolderSettings &settings)
{
    const FolderSettings before = settings_;
    settings_ = settings;
    if (!root_)
        return;
    const bool readsAgain = before.comparison != settings.comparison || before.nameFilter != settings.nameFilter
                            || before.otherFilters != settings.otherFilters
                            || before.alignmentOverrides != settings.alignmentOverrides
                            || before.handling.followLinks != settings.handling.followLinks
                            || before.handling.archives != settings.handling.archives
                            || isFlat(before) != isFlat(settings);
    if (!readsAgain) {
        queueByItself(root_.get()); // the folders the changed handling or structure wants scanned
        return;
    }
    contentQueue_.stop();
    if (before.comparison.contentMethod != settings.comparison.contentMethod
        || (!before.comparison.compareContents && settings.comparison.compareContents)) {
        forEachInside(root_.get(), [](FolderNode *node) {
            node->contents = {};
            node->canMerge.reset();
        });
    }
    refreshAll();
}

void FolderComparison::scan(const FolderNode *folder)
{
    if (folder->isFolder && folder->scanState != ScanState::Scanned)
        queueScan(own(folder), SubfolderScan::AsConfigured, true);
}

void FolderComparison::scanWithSubfolders(const FolderNode *folder)
{
    std::vector<FolderNode *> folders{own(folder)};
    while (!folders.empty()) {
        FolderNode *next = folders.back();
        folders.pop_back();
        if (!next->isFolder || (next->isExcluded() && next != folder))
            continue;
        if (next->scanState != ScanState::Scanned) {
            queueScan(next, SubfolderScan::All, true);
            continue;
        }
        if (next->isInScanQueue || next->scanJob != 0)
            next->subfolders = SubfolderScan::All;
        for (const auto &child : next->children)
            folders.push_back(child.get());
    }
}

bool FolderComparison::canOpenArchive(const FolderNode &node)
{
    if (node.isFolder || !node.parent)
        return false;
    for (const Side side : allSides) {
        if (node.has(side) && !node.entry(side)->isArchive)
            return false;
    }
    return true;
}

void FolderComparison::openArchive(const FolderNode *line)
{
    if (!canOpenArchive(*line))
        return;
    FolderNode *node = own(line);
    FolderNode *folder = node->parent;
    emit childrenAboutToChange(folder);
    contentQueue_.forget({node});
    const FolderSummary before = contribution(*node);
    for (const Side side : allSides) {
        if (!node->has(side))
            continue;
        openedArchives_[index(side)].insert(node->pathOnDisk(side));
        node->entries[index(side)]->type = EntryType::Folder;
        // As in a comparison of folders, whatever the archives are themselves.
        node->entries[index(side)]->error.clear();
    }
    node->isFolder = true;
    node->isSortedAsFile = true;
    node->contents = {};
    node->quick = {};
    node->errors = {};
    node->summary = std::make_unique<FolderSummary>();
    node->scanState = ScanState::NotScanned;
    updateStatus(node, settings_.comparison);
    changeAncestors(node, before, contribution(*node));
    emit childrenChanged(folder);
    queueScan(node, SubfolderScan::AsConfigured, true);
}

void FolderComparison::refresh(const FolderNode *node)
{
    FolderNode *folder = own(node->isFolder ? node : node->parent);
    if (folder)
        queueScan(folder, SubfolderScan::Refresh, true);
}

void FolderComparison::refreshFolder(const FolderNode *node)
{
    FolderNode *folder = own(node);
    if (folder->scanJob != 0) {
        // What the running job has read may be older than this.
        scanJobs_.cancel(folder->scanJob);
        folder->scanJob = 0;
        queueScan(folder, folder->subfolders, true);
        return;
    }
    queueScan(folder, SubfolderScan::AsConfigured, true);
}

void FolderComparison::refreshAll()
{
    if (!root_)
        return;
    setup_ = std::make_shared<ScanSetup>(sources_, settings_, kind_ == Kind::Merge);
    cancelScans();
    queueScan(root_.get(), SubfolderScan::Refresh, true);
}

void FolderComparison::cancelScans()
{
    scanJobs_.cancelAll();
    scanQueue_.clear();
    if (!root_)
        return;
    forEachInside(root_.get(), [this](FolderNode *node) {
        node->scanJob = 0;
        node->isInScanQueue = false;
        node->compareWhenScanned.reset();
        if (node->scanState == ScanState::Waiting) {
            node->scanState = ScanState::NotScanned;
            emit nodeChanged(node);
        }
    });
}

void FolderComparison::stop()
{
    contentQueue_.stop();
    cancelScans();
    reportScanning();
}

void FolderComparison::queueScan(FolderNode *folder, SubfolderScan subfolders, bool first)
{
    if (folder->isLoop)
        return;
    const bool waits = folder->isInScanQueue || folder->scanJob != 0;
    folder->subfolders = waits ? std::max(folder->subfolders, subfolders) : subfolders;
    if (folder->scanJob != 0) {
        if (subfolders != SubfolderScan::Refresh)
            return;
        // What the running job has read may be older than this refresh.
        scanJobs_.cancel(folder->scanJob);
        folder->scanJob = 0;
    }
    if (folder->isInScanQueue) {
        if (!first)
            return;
        std::erase(scanQueue_, folder);
    }
    folder->isInScanQueue = true;
    if (first)
        scanQueue_.push_front(folder);
    else
        scanQueue_.push_back(folder);
    // A folder that is read again keeps showing what it showed.
    if (folder->scanState != ScanState::Scanned && folder->scanState != ScanState::Waiting) {
        const FolderSummary before = contribution(*folder);
        folder->scanState = ScanState::Waiting;
        folder->errors = {};
        updateStatus(folder, settings_.comparison);
        changeAncestors(folder, before, contribution(*folder));
        emit nodeChanged(folder);
    }
    startScans();
}

void FolderComparison::startScans()
{
    while (scanJobs_.hasRoom() && !scanQueue_.empty()) {
        FolderNode *folder = scanQueue_.front();
        scanQueue_.pop_front();
        folder->isInScanQueue = false;
        startScan(folder);
    }
    reportScanning();
}

void FolderComparison::startScan(FolderNode *folder)
{
    ScanRequest request;
    for (const Side side : allSides) {
        request.present[index(side)] = folder->has(side);
        if (!folder->has(side))
            continue;
        request.paths[index(side)] = folder->pathOnDisk(side);
        request.filters[index(side)] = folder->filters[index(side)];
        request.openedArchives[index(side)] = openedArchives_[index(side)];
        for (const FolderNode *above = folder; above; above = above->parent) {
            if (above->entry(side)->identity.isKnown())
                request.ancestors[index(side)].push_back(above->entry(side)->identity);
        }
    }
    const bool flat = isFlat(settings_);
    folder->scanJob = scanJobs_.start([this, folder, request, flat, setup = setup_](const JobToken &token) {
        auto outcome = std::make_shared<ScanOutcome>(flat ? scanFlat(*setup, token)
                                                          : scanFolder(*setup, request, token));
        // The folder is there when this runs: the job of a folder that goes is cancelled.
        return BackgroundJobs::Delivery([this, folder, outcome] {
            folder->scanJob = 0;
            install(folder, outcome.get());
            startScans();
        });
    });
}

void FolderComparison::install(FolderNode *folder, ScanOutcome *outcome)
{
    const SubfolderScan subfolders = folder->subfolders;
    const FolderSummary before = contribution(*folder);
    emit childrenAboutToChange(folder);
    folder->errors = outcome->errors;
    if (outcome->failed()) {
        folder->scanState = ScanState::Failed;
        forget(folder->children);
        folder->children.clear();
    } else {
        folder->scanState = ScanState::Scanned;
        for (const Side side : allSides) {
            if (folder->has(side))
                folder->entries[index(side)]->identity = outcome->identities[index(side)];
        }
        takeOver(folder, std::move(outcome->children));
    }
    updateStatus(folder, settings_.comparison);
    recalculateSummary(folder);
    changeAncestors(folder, before, contribution(*folder));
    emit childrenChanged(folder);
    for (const QString &text : std::as_const(outcome->messages))
        emit message(text);
    followUp(folder, subfolders);
}

void FolderComparison::takeOver(FolderNode *folder, std::vector<std::unique_ptr<FolderNode>> children)
{
    // Most lines are still there, in the same order; names are only looked up where that ends.
    QHash<QByteArray, std::size_t> known;
    std::vector<std::unique_ptr<FolderNode>> old = std::move(folder->children);
    std::size_t next = 0;
    const auto placeOf = [&](const FolderNode &child) {
        if (next < old.size() && old[next] && isSameLine(*old[next], child))
            return next;
        if (known.isEmpty()) {
            for (std::size_t i = 0; i < old.size(); ++i) {
                if (old[i])
                    known.insert(lineKey(*old[i]), i);
            }
        }
        return known.value(lineKey(child), old.size());
    };
    for (auto &child : children) {
        if (const std::size_t place = old.empty() ? 0 : placeOf(*child); place < old.size() && old[place]) {
            update(old[place].get(), child.get());
            child = std::move(old[place]);
            next = place + 1;
        }
        child->parent = folder;
        child->isIgnored = child->isIgnored || (folder->isIgnored && folder->parent);
        updateStatus(child.get(), settings_.comparison);
    }
    std::erase(old, nullptr);
    forget(old);
    folder->children = std::move(children);
}

void FolderComparison::update(FolderNode *kept, FolderNode *fresh)
{
    bool changed = false;
    for (const Side side : allSides) {
        if (!kept->has(side))
            continue;
        FolderEntry &before = *kept->entries[index(side)];
        FolderEntry &after = *fresh->entries[index(side)];
        if (!before.isSameVersionAs(after))
            changed = true;
        else if (!after.crc)
            after.crc = before.crc;
        before = std::move(after);
    }
    kept->filters = fresh->filters;
    kept->quick = fresh->quick;
    kept->isSortedAsFile = fresh->isSortedAsFile;
    kept->otherSideUncertain = fresh->otherSideUncertain;
    if (kept->isFolder) {
        if (fresh->isLoop || kept->isLoop) {
            forget(kept->children);
            kept->children.clear();
            kept->isLoop = fresh->isLoop;
            kept->scanState = fresh->scanState;
            kept->errors = fresh->errors;
            recalculateSummary(kept);
        }
    } else if (changed) {
        contentQueue_.forget({kept});
        kept->contents = {};
        kept->canMerge.reset();
        kept->errors = {};
    }
}

void FolderComparison::forget(const std::vector<std::unique_ptr<FolderNode>> &nodes)
{
    if (nodes.empty())
        return;
    QSet<const FolderNode *> gone;
    for (const auto &node : nodes) {
        forEachInside(node.get(), [this, &gone](FolderNode *inside) {
            gone.insert(inside);
            if (inside->scanJob != 0)
                scanJobs_.cancel(inside->scanJob);
        });
    }
    std::erase_if(scanQueue_, [&gone](const FolderNode *folder) { return gone.contains(folder); });
    contentQueue_.forget(gone);
}

bool FolderComparison::scansByItself(const FolderNode &folder) const
{
    if (!settings_.handling.scanInBackground || folder.isExcluded())
        return false;
    if (!folder.isOrphan() || settings_.handling.scanTopLevelOrphans)
        return true;
    // An orphan folder only holds orphans, but whether it shows any depends on the filters.
    const bool filesFiltered = settings_.nameFilter.toText() != QLatin1String("*.*")
                               || !settings_.otherFilters.isEmpty();
    return filesFiltered || settings_.view.structure == FolderStructure::OnlyFiles;
}

void FolderComparison::queueByItself(FolderNode *folder)
{
    std::vector<FolderNode *> wanted;
    forEachInside(folder, [this, &wanted](FolderNode *node) {
        if (node->isFolder && node->scanState == ScanState::NotScanned && scansByItself(*node))
            wanted.push_back(node);
    });
    for (FolderNode *node : wanted)
        queueScan(node, SubfolderScan::AsConfigured, false);
}

void FolderComparison::followUp(FolderNode *folder, SubfolderScan subfolders)
{
    const std::optional<ContentMethod> method = folder->compareWhenScanned;
    folder->compareWhenScanned.reset();
    for (const auto &child : folder->children) {
        if (child->isExcluded())
            continue;
        if (!child->isFolder) {
            if (method)
                contentQueue_.compare(child.get(), *method);
            else
                compareWanted(child.get());
            continue;
        }
        const bool wasScanned = child->scanState == ScanState::Scanned || child->scanState == ScanState::Failed;
        if (method)
            child->compareWhenScanned = method;
        if (subfolders == SubfolderScan::All || method)
            queueScan(child.get(), SubfolderScan::All, false);
        else if (wasScanned && subfolders == SubfolderScan::Refresh)
            queueScan(child.get(), SubfolderScan::Refresh, false);
        else if (!wasScanned && scansByItself(*child))
            queueScan(child.get(), SubfolderScan::AsConfigured, false);
    }
}

void FolderComparison::compareWanted(FolderNode *node)
{
    for (const Pair pair : allPairs) {
        const ContentResult known = node->contents[index(pair)];
        const bool unknown = known == ContentResult::NotCompared || known == ContentResult::Cancelled;
        if (unknown && node->canCompareContents(pair, settings_.comparison.contentMethod)
            && needsContents(node->quick[index(pair)], settings_.comparison)) {
            contentQueue_.compare(node, settings_.comparison.contentMethod);
            return;
        }
    }
}

void FolderComparison::compareContents(const FolderNode *node, ContentMethod method)
{
    std::vector<FolderNode *> nodes{own(node)};
    while (!nodes.empty()) {
        FolderNode *next = nodes.back();
        nodes.pop_back();
        if (next->isExcluded() && next != node)
            continue;
        if (!next->isFolder) {
            contentQueue_.compare(next, method);
        } else if (next->scanState != ScanState::Scanned) {
            // Orphans have nothing to be compared with.
            if (!next->isOrphan()) {
                next->compareWhenScanned = method;
                queueScan(next, SubfolderScan::All, false);
            }
        } else {
            for (const auto &child : next->children)
                nodes.push_back(child.get());
        }
    }
}

void FolderComparison::calculateCrc(const FolderNode *node, Side side)
{
    contentQueue_.calculateCrc(own(node), side);
}

void FolderComparison::reclassify(FolderNode *node)
{
    const FolderSummary before = contribution(*node);
    updateStatus(node, settings_.comparison);
    changeAncestors(node, before, contribution(*node));
    emit nodeChanged(node);
}

void FolderComparison::receiveContents(FolderNode *node, const ContentQueue::Result &result)
{
    bool compared = false;
    for (const Pair pair : allPairs) {
        const auto &outcome = result.outcomes[index(pair)];
        if (outcome) {
            node->contents[index(pair)] = outcome->result;
            compared = true;
        }
    }
    for (const Side side : allSides) {
        if (node->has(side) && result.crcs[index(side)])
            node->entries[index(side)]->crc = result.crcs[index(side)];
    }
    // A CRC alone says nothing about the merge.
    if (compared) {
        node->canMerge = result.canMerge;
        node->errors[index(Side::Left)] = result.error;
    }
    reclassify(node);
    if (!result.error.isEmpty())
        emit message(result.error);
}

void FolderComparison::setContentResult(const FolderNode *node, Pair pair, ContentResult result)
{
    if (!node->canCompareContents(pair))
        return;
    own(node)->contents[index(pair)] = result;
    reclassify(own(node));
}

void FolderComparison::setIgnored(const FolderNode *node, bool ignored)
{
    std::vector<FolderNode *> nodes;
    forEachInside(own(node), [&nodes](FolderNode *inside) { nodes.push_back(inside); });
    for (FolderNode *inside : nodes) {
        inside->isIgnored = ignored;
        reclassify(inside);
    }
}

void FolderComparison::reportScanning()
{
    if (reportedScanning_ == isScanning())
        return;
    reportedScanning_ = isScanning();
    emit scanningChanged(reportedScanning_);
}

} // namespace chrono_compare::folders
