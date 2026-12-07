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

#include "content_queue.h"

#include "places/places.h"

// --- Version ------------------------------------------------------------
// content_queue.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

// More at a time makes a spinning disk slower, not faster.
constexpr int jobsAtATime = 2;

using Result = ContentQueue::Result;

Result compareLine(const PerSide<ContentFile> &files, const std::array<bool, 3> &wanted, ContentMethod method,
                   const RulesComparer *rules, const JobToken &token)
{
    Result result;
    PerSide<ContentFile> known = files; // a CRC is read once, also when a file is in two pairs
    bool allDiffer = true;
    for (const Pair pair : allPairs) {
        if (!wanted[index(pair)])
            continue;
        ContentFile &first = known[index(firstSide(pair))];
        ContentFile &second = known[index(secondSide(pair))];
        const ContentOutcome outcome = compareContents(first, second, method, rules, token);
        if (outcome.firstCrc)
            first.entry.crc = outcome.firstCrc;
        if (outcome.secondCrc)
            second.entry.crc = outcome.secondCrc;
        if (!outcome.error.isEmpty())
            result.error = outcome.error;
        allDiffer = allDiffer && !isSame(outcome.result) && outcome.result != ContentResult::Error;
        result.outcomes[index(pair)] = outcome;
    }
    for (const Side side : allSides)
        result.crcs[index(side)] = known[index(side)].entry.crc;
    const bool threeSides = wanted[0] && wanted[1] && wanted[2];
    if (threeSides && allDiffer && rules && method == ContentMethod::Rules) {
        result.canMerge = rules->canMerge(files[index(Side::Left)], files[index(Side::Center)],
                                          files[index(Side::Right)], token);
    }
    return result;
}

} // namespace

ContentQueue::ContentQueue(Receive receive, QObject *parent)
    : QObject(parent)
    , receive_(std::move(receive))
    , jobs_(jobsAtATime)
{
}

PerSide<ContentFile> ContentQueue::files(const FolderNode &node) const
{
    PerSide<ContentFile> result;
    for (const Side side : allSides) {
        if (node.has(side))
            result[index(side)] = {sources_[index(side)], node.pathOnDisk(side), *node.entry(side)};
    }
    return result;
}

void ContentQueue::compare(FolderNode *node, ContentMethod method)
{
    bool any = false;
    for (const Pair pair : allPairs)
        any = any || node->canCompareContents(pair);
    if (any)
        add({node, method, {}});
}

void ContentQueue::calculateCrc(FolderNode *node, Side side)
{
    if (node->has(side) && node->entry(side)->type == EntryType::File && !node->entry(side)->crc)
        add({node, ContentMethod::Crc, side});
}

void ContentQueue::add(const Item &item)
{
    if (!waitingItems_.insert(item).second)
        return;
    waiting_.push_back(item);
    startNext();
    emit countChanged();
}

void ContentQueue::startNext()
{
    while (!paused_ && jobs_.hasRoom() && !waiting_.empty()) {
        const Item item = waiting_.front();
        waiting_.pop_front();
        waitingItems_.erase(item);
        const PerSide<ContentFile> lineFiles = files(*item.node);
        std::array<bool, 3> wanted{};
        for (const Pair pair : allPairs)
            wanted[index(pair)] = item.node->canCompareContents(pair);
        auto id = std::make_shared<quint64>(0);
        *id = jobs_.start([this, id, item, lineFiles, wanted, rules = rules_](const JobToken &token) {
            const places::JobScope scope([&token] { return token.isCancelled(); });
            auto result = std::make_shared<Result>();
            if (item.crcOf) {
                result->crcs[index(*item.crcOf)] = fileCrc(lineFiles[index(*item.crcOf)], token, &result->error);
            } else {
                *result = compareLine(lineFiles, wanted, item.method, rules.get(), token);
            }
            return BackgroundJobs::Delivery([this, id, result] {
                FolderNode *node = running_.take(*id);
                startNext();
                if (node)
                    receive_(node, *result);
                emit countChanged();
            });
        });
        running_.insert(*id, item.node);
    }
}

void ContentQueue::setPaused(bool paused)
{
    paused_ = paused;
    jobs_.setPaused(paused);
    startNext();
}

void ContentQueue::stop()
{
    jobs_.cancelAll();
    running_.clear();
    waiting_.clear();
    waitingItems_.clear();
    emit countChanged();
}

void ContentQueue::forget(const QSet<const FolderNode *> &nodes)
{
    std::erase_if(waiting_, [&nodes](const Item &item) { return nodes.contains(item.node); });
    std::erase_if(waitingItems_, [&nodes](const Item &item) { return nodes.contains(item.node); });
    for (auto running = running_.begin(); running != running_.end();) {
        if (nodes.contains(running.value())) {
            jobs_.cancel(running.key());
            running = running_.erase(running);
        } else {
            ++running;
        }
    }
    startNext();
    emit countChanged();
}

} // namespace chrono_compare::folders
