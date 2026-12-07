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

#include "background_jobs.h"
#include "folder_node.h"

#include <QSet>

#include <deque>
#include <set>

// --- Version ------------------------------------------------------------
// content_queue.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// The contents still to be compared, a few at a time in the background.
class ContentQueue : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        std::array<std::optional<ContentOutcome>, 3> outcomes;
        PerSide<std::optional<quint32>> crcs;
        std::optional<bool> canMerge;
        QString error;
    };
    using Receive = std::function<void(FolderNode *, const Result &)>;

    ContentQueue(Receive receive, QObject *parent);

    void setSources(const PerSide<std::shared_ptr<const FolderSource>> &sources) { sources_ = sources; }
    void setRules(std::shared_ptr<const RulesComparer> rules) { rules_ = std::move(rules); }

    // Compares every pair of the line whose contents can be compared.
    void compare(FolderNode *node, ContentMethod method);
    void calculateCrc(FolderNode *node, Side side);

    void setPaused(bool paused);
    bool isPaused() const { return paused_; }

    // Forgets everything that waits or runs.
    void stop();
    void forget(const QSet<const FolderNode *> &nodes);

    int count() const { return static_cast<int>(waiting_.size() + running_.size()); }

signals:
    void countChanged();

private:
    struct Item
    {
        FolderNode *node = nullptr;
        ContentMethod method = ContentMethod::Binary;
        std::optional<Side> crcOf;

        auto operator<=>(const Item &) const = default;
    };

    void add(const Item &item);
    void startNext();
    PerSide<ContentFile> files(const FolderNode &node) const;

    Receive receive_;
    PerSide<std::shared_ptr<const FolderSource>> sources_;
    std::shared_ptr<const RulesComparer> rules_;
    BackgroundJobs jobs_;
    std::deque<Item> waiting_;
    std::set<Item> waitingItems_; // the same ones, so that none waits twice
    QHash<quint64, FolderNode *> running_;
    bool paused_ = false;
};

} // namespace chrono_compare::folders
