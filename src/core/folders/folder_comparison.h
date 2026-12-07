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

#include "content_queue.h"
#include "folder_scan.h"

#include <deque>

// --- Version ------------------------------------------------------------
// folder_comparison.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Archives opened as folders
// v0.0.13: One folder read again without its subfolders
// v0.0.3: Initial release

namespace chrono_compare::folders {

// A comparison of two folder trees, or of two or three for a Folder Merge. Reading and comparing happen on worker
// threads; the tree and the signals belong to the thread of this object. A FolderNode stays the same object while its
// item is there, also through a refresh.
class FolderComparison : public QObject
{
    Q_OBJECT

public:
    enum class Kind { Compare, Merge };

    explicit FolderComparison(Kind kind, QObject *parent = nullptr);
    ~FolderComparison() override;

    // The rules-based comparison; without one it is a binary comparison.
    void setRulesComparer(std::shared_ptr<const RulesComparer> rules);

    // Begins a new comparison. The center is only for a merge, and may be nothing.
    void start(std::shared_ptr<const FolderSource> left, std::shared_ptr<const FolderSource> right,
               std::shared_ptr<const FolderSource> center, const FolderSettings &settings);

    // Takes over changed settings. Only what is needed is read again; a change of the view alone reads nothing.
    void setSettings(const FolderSettings &settings);
    const FolderSettings &settings() const { return settings_; }

    // Nothing before the first start().
    const FolderNode *root() const { return root_.get(); }

    // Scans a folder now, before all others: the person opens it.
    void scan(const FolderNode *folder);
    void scanWithSubfolders(const FolderNode *folder);

    // Makes a line of archives a folder; it stays one until the comparison begins anew.
    void openArchive(const FolderNode *node);
    static bool canOpenArchive(const FolderNode &node);

    // Reads again what is known of a folder, or of the folder that holds a file. Results of contents stay for files
    // that did not change.
    void refresh(const FolderNode *node);
    void refreshAll();
    // The folder alone; what is known of its subfolders stays.
    void refreshFolder(const FolderNode *folder);

    // Ends all scanning and comparing; what was not reached stays as it is.
    void stop();
    bool isScanning() const { return !scanQueue_.empty() || !scanJobs_.isIdle(); }

    // Compares contents on demand; of a folder all its files, also those still to be scanned.
    void compareContents(const FolderNode *node, ContentMethod method);

    // For the CRC column.
    void calculateCrc(const FolderNode *node, Side side);

    void setComparingPaused(bool paused) { contentQueue_.setPaused(paused); }
    bool isComparingPaused() const { return contentQueue_.isPaused(); }
    int comparisonsLeft() const { return contentQueue_.count(); }

    // The result of a comparison made elsewhere, such as in a file session.
    void setContentResult(const FolderNode *node, Pair pair, ContentResult result);

    // Ignored: the differences of a line, and of all in a folder, are suppressed.
    void setIgnored(const FolderNode *node, bool ignored);

signals:
    void aboutToReset();
    void wasReset();

    // Around every change of the children of a folder; the summaries of the folders above it change too.
    void childrenAboutToChange(const chrono_compare::folders::FolderNode *folder);
    void childrenChanged(const chrono_compare::folders::FolderNode *folder);

    // A line changed in itself; the summaries of the folders above it change too.
    void nodeChanged(const chrono_compare::folders::FolderNode *node);

    void scanningChanged(bool scanning);
    void comparisonsLeftChanged(int count);

    // Something for the log.
    void message(const QString &text);

private:
    void queueScan(FolderNode *folder, SubfolderScan subfolders, bool first);
    void startScans();
    void startScan(FolderNode *folder);
    void install(FolderNode *folder, ScanOutcome *outcome);
    void takeOver(FolderNode *folder, std::vector<std::unique_ptr<FolderNode>> children);
    void update(FolderNode *kept, FolderNode *fresh);
    void followUp(FolderNode *folder, SubfolderScan subfolders);
    bool scansByItself(const FolderNode &folder) const;
    void queueByItself(FolderNode *folder);
    void forget(const std::vector<std::unique_ptr<FolderNode>> &nodes);
    void cancelScans();
    void compareWanted(FolderNode *node);
    void receiveContents(FolderNode *node, const ContentQueue::Result &result);
    void reclassify(FolderNode *node);
    void reportScanning();

    Kind kind_;
    FolderSettings settings_;
    PerSide<std::shared_ptr<const FolderSource>> sources_;
    std::shared_ptr<const ScanSetup> setup_;
    std::unique_ptr<FolderNode> root_;
    PerSide<QSet<QByteArray>> openedArchives_;
    std::deque<FolderNode *> scanQueue_;
    BackgroundJobs scanJobs_;
    ContentQueue contentQueue_;
    bool reportedScanning_ = false;
};

} // namespace chrono_compare::folders
