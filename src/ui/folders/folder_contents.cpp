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

#include "folders/folder_contents.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QPointer>
#include <QProgressDialog>
#include <QTimer>

// --- Version ------------------------------------------------------------
// folder_contents.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Says when reading was stopped
// v0.0.13: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int showAfterMilliseconds = 500;

void find(const FolderNode& folder, const FolderRowKey& folderKey, const QSet<FolderRowKey>& keys,
          QHash<FolderRowKey, const FolderNode*>& found)
{
    for (const auto& child : folder.children) {
        const FolderRowKey key = folderNodeKey(folderKey, *child);
        if (keys.contains(key)) {
            found.insert(key, child.get());
        }
        if (found.size() < keys.size()) {
            find(*child, key, keys, found);
        }
    }
}

bool isWhole(const FolderNode& folder)
{
    const bool isRead = folder.scanState == ScanState::Scanned || folder.scanState == ScanState::Failed;
    return isRead && folder.summary->pending == 0 && folder.summary->unscannedOrphans == 0;
}

} // namespace

QHash<FolderRowKey, const FolderNode*> findFolderNodes(const FolderComparison& comparison,
                                                       const QSet<FolderRowKey>& keys)
{
    QHash<FolderRowKey, const FolderNode*> found;
    if (const FolderNode* root = comparison.root()) {
        const FolderRowKey rootKey = folderNodeKey(*root);
        if (keys.contains(rootKey)) {
            found.insert(rootKey, root);
        }
        find(*root, rootKey, keys, found);
    }
    return found;
}

const FolderNode* findFolderNode(const FolderComparison& comparison, Side side, const QString& relativePath,
                                 const FolderNode** nearestFolder)
{
    const FolderNode* node = comparison.root();
    const QStringList names = relativePath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString& name : names) {
        if (node == nullptr) {
            return nullptr;
        }
        if (nearestFolder != nullptr && node->isFolder) {
            *nearestFolder = node;
        }
        const FolderNode* next = nullptr;
        for (const auto& child : node->children) {
            if (child->has(side) && child->entry(side)->name == name) {
                next = child.get();
                break;
            }
        }
        node = next;
    }
    if (nearestFolder != nullptr && node != nullptr && node->isFolder) {
        *nearestFolder = node;
    }
    return node;
}

FoldersRead readFoldersWhole(FolderComparison* comparison, const QSet<FolderRowKey>& keys, QWidget* parent)
{
    const QPointer<FolderComparison> still(comparison);
    const auto unread = [&still, &keys] {
        QList<const FolderNode*> folders;
        const QHash<FolderRowKey, const FolderNode*> found = findFolderNodes(*still, keys);
        for (const FolderNode* node : found) {
            if (node->isFolder && !node->isLoop && !isWhole(*node)) {
                folders.append(node);
            }
        }
        return folders;
    };
    const QList<const FolderNode*> toRead = unread();
    if (toRead.isEmpty()) {
        return FoldersRead::Whole;
    }
    for (const FolderNode* folder : toRead) {
        comparison->scanWithSubfolders(folder);
    }
    const QPointer<QProgressDialog> progress =
        new QProgressDialog(QCoreApplication::translate("FolderContents", "Reading the folders..."),
                            QCoreApplication::translate("FolderContents", "Cancel"), 0, 0, parent);
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(showAfterMilliseconds);
    QEventLoop loop;
    QObject::connect(comparison, &QObject::destroyed, &loop, &QEventLoop::quit);
    QObject::connect(progress, &QObject::destroyed, &loop, &QEventLoop::quit);
    QObject::connect(progress, &QProgressDialog::canceled, &loop, &QEventLoop::quit);
    // A look at all the lines is not worth each folder that is read.
    QTimer look;
    look.setInterval(50);
    QObject::connect(&look, &QTimer::timeout, &loop, [&] {
        if (!still || !still->isScanning() || unread().isEmpty()) {
            loop.quit();
        }
    });
    look.start();
    loop.exec();
    const bool goesOn = still && progress && !progress->wasCanceled();
    delete progress;
    if (!goesOn) {
        return FoldersRead::Cancelled;
    }
    return unread().isEmpty() ? FoldersRead::Whole : FoldersRead::Stopped;
}

} // namespace chrono_compare
