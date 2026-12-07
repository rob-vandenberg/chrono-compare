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

#include "folders/file_operation_requests.h"
#include "operations/operation_builders.h"
#include "operations/operation_job.h"

#include <QHash>
#include <QObject>

// --- Version ------------------------------------------------------------
// folder_file_operations.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Prompts are asked; folders that are not whole are left alone
// v0.0.13: Initial release

namespace chrono_compare {

namespace operations {
class OperationRunner;
struct SelectionSummary;
} // namespace operations

// The file operations of the folder views: asks what must be asked, finds out what they include, and has them run.
class FolderFileOperations : public QObject, public FileOperationRequests
{
    Q_OBJECT

public:
    using QObject::QObject;

    bool isAvailable(const FileOperationRequest& request) const override;
    void run(const FileOperationRequest& request) override;
    void runSynchronization(const FileOperationRequest& request, const QString& title,
                            const QList<operations::Action>& actions, bool useTrash) override;
    void runMerge(const FileOperationRequest& request, const QString& title, const QList<operations::Action>& actions,
                  const std::shared_ptr<const void>& keptAlive) override;
    bool isRunning(const QWidget* view) const override;
    void cancel(const QWidget* view) override;

private:
    void copyOrMove(const FileOperationRequest& request, bool moves, std::optional<folders::Side> to);
    void exchange(const FileOperationRequest& request);
    void copyOrMoveToFolder(const FileOperationRequest& request, bool moves);
    void deleteItems(const FileOperationRequest& request);
    void rename(const FileOperationRequest& request);
    void changeAttributes(const FileOperationRequest& request);
    void touch(const FileOperationRequest& request);
    void makeNewFolder(const FileOperationRequest& request);
    void synchronize(const FileOperationRequest& request);

    // False, and told, when they are not.
    bool readWhole(const FileOperationRequest& request, const QSet<FolderRowKey>& keys);
    // The items as the operations take them; those whose names cannot be worked with are left out and logged.
    QList<operations::OperationItem> itemsOf(const FileOperationRequest& request) const;
    operations::OperationRequest newOperation(const FileOperationRequest& request, const QString& title) const;
    // Adds what the filters hide in the folders, and starts it.
    void start(const FileOperationRequest& request, operations::OperationRequest operation, bool includeHidden);
    void startRunning(const FileOperationRequest& request, const operations::OperationRequest& operation);

    QHash<const QObject*, operations::OperationRunner*> m_runners;
};

} // namespace chrono_compare
