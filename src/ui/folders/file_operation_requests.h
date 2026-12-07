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

#include "folders/folder_comparison.h"
#include "folders/folder_row_model.h"
#include "operations/operation_request.h"

#include <QList>
#include <QPointer>
#include <QSet>
#include <QSettings>
#include <QWidget>

#include <functional>
#include <memory>

// --- Version ------------------------------------------------------------
// file_operation_requests.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Folder Merge
// v0.0.13: Availability from counts alone
// v0.0.10: Initial release

namespace chrono_compare {

enum class FileOperation {
    CopyToRight,
    CopyToLeft,
    CopyToSide, // asks which side
    MoveToRight,
    MoveToLeft,
    MoveToSide,
    Exchange,
    CopyToFolder,
    MoveToFolder,
    Delete,
    Rename,
    Attributes,
    Touch,
    NewFolder,
    UpdateRight, // the synchronizations
    UpdateLeft,
    UpdateBoth,
    MirrorToRight,
    MirrorToLeft,
};

// One selected line, with the sides that are selected. The paths stay true when the line itself goes away.
struct FileOperationItem
{
    const folders::FolderNode* node = nullptr; // only while the request is being answered; never kept
    bool isFolder = false;
    folders::PerSide<bool> selected{};
    folders::PerSide<bool> present{};
    // Relative to the base folder, in the bytes on disk; of a side without the item, where it would be.
    folders::PerSide<QByteArray> paths{};
    FolderRowKey key{};
    bool isOpen = false; // an open folder
};

// What is selected, counted.
struct FileOperationSelection
{
    int files = 0;   // lines
    int folders = 0;
    int left = 0;    // items on this side
    int right = 0;
    bool anyPair = false; // a line with an item on both sides, whichever is selected
};

struct FileOperationRequest
{
    FileOperation operation = FileOperation::Delete;
    FileOperationSelection selection{};
    QList<FileOperationItem> items{};                // in the order they are shown; only to run
    folders::PerSide<QString> baseFolders{};         // empty: the side has none
    folders::FolderSettings settings{};              // the filters, the handling, and the sides that may not change
    folders::PerSide<QByteArray> newFolderParents{}; // for NewFolder: the folder it is made in, on each side
    folders::PerSide<bool> newFolderSides{};
    QPointer<folders::FolderComparison> comparison{}; // null once the view was closed
    QPointer<QWidget> view{};                         // the parent of dialogs; the work ends with it
    QSettings* options = nullptr;                     // the options of the program
    std::function<void(const QString&)> log{};        // both on the GUI thread, also after the view was closed
    // The absolute folders in which something may have changed.
    std::function<void(const QSet<QString>& folders)> finished{};
};

// Carries out the file operations of the folder views. Built in its own step; without one the commands are disabled.
class FileOperationRequests
{
public:
    virtual ~FileOperationRequests() = default;

    // Whether the command is enabled. Called often and on the GUI thread, so it never looks at a disk.
    virtual bool isAvailable(const FileOperationRequest& request) const = 0;

    // Asks what must be asked and returns; the work runs on other threads.
    virtual void run(const FileOperationRequest& request) = 0;

    // Carries out what a Folder Sync has decided on.
    virtual void runSynchronization(const FileOperationRequest& request, const QString& title,
                                    const QList<operations::Action>& actions, bool useTrash) = 0;

    // Carries out what a Folder Merge has decided on; keptAlive stays until it ends.
    virtual void runMerge(const FileOperationRequest& request, const QString& title,
                          const QList<operations::Action>& actions, const std::shared_ptr<const void>& keptAlive) = 0;

    // Whether something runs for a view, and its end, as soon as it can.
    virtual bool isRunning(const QWidget* view) const = 0;
    virtual void cancel(const QWidget* view) = 0;

    // The one the folder views use; null at first.
    static FileOperationRequests* instance();
    static void setInstance(std::unique_ptr<FileOperationRequests> requests);
};

} // namespace chrono_compare
