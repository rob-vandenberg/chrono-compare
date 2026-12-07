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

#include "files/backup.h"
#include "operations/operation_settings.h"

#include <QDateTime>
#include <QList>
#include <QString>

#include <functional>
#include <memory>
#include <optional>

// --- Version ------------------------------------------------------------
// operation_request.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives that are treated as folders
// v0.0.15: Deleting what may not be there; what must stay until the end
// v0.0.13: Refused when a file changed since it was seen
// v0.0.7: Initial release

namespace chrono_compare::operations {

enum class ActionKind { Copy, Move, Delete, Exchange, Rename, SetPermissions, Touch, NewFolder };

// What the person saw of a file, before it was decided what to do with it.
struct ItemVersion
{
    bool exists = true;
    qint64 size = 0;
    qint64 modified = 0; // milliseconds since 1970, UTC

    bool operator==(const ItemVersion&) const = default;
};

// One thing to do. To copy, move, exchange or delete a folder includes all it
// holds, as far as the filter lets it through.
struct Action
{
    ActionKind kind = ActionKind::Copy;
    QString source; // what is acted on; empty for a new folder
    QString target; // copy, move, exchange, rename: the other path; new folder: the folder
    QString relativePath; // for the filter and the view
    bool withContents = true; // false: the folder alone, its contents are actions of their own
    bool onlyIfExists = false;     // Delete: nothing is wrong when it is not there
    bool confirmReplacing = false; // the person did not see what is at the target
    quint32 setPermissions = 0; // SetPermissions: the bits to set and to clear
    quint32 clearPermissions = 0;
    std::optional<QDateTime> modified; // Touch: the time; otherwise the time of the target
    // Of a file: refused when it is something else by now.
    std::optional<ItemVersion> sourceAsSeen;
    std::optional<ItemVersion> targetAsSeen;
};

struct ContainedItem
{
    QString path;
    QString relativePath;
    bool isFolder = false;
};
// Whether an item inside a folder takes part. Called on the worker thread.
using ItemFilter = std::function<bool(const ContainedItem&)>;

struct OperationRequest
{
    QString title; // "Copy to Right"; for the progress window and the log
    QList<Action> actions;
    // Whether the contents of an archive take part one by one, as those of a folder do. Called on the worker thread.
    std::function<bool(const QString& path)> isArchiveOpened;
    ItemFilter filter; // none: everything inside a folder takes part
    FileOperationSettings settings;
    BackupSettings backup;
    bool useTrash = true;
    // Copying, attributes and touching; to move, exchange or delete, a link is always itself.
    bool followLinks = false;
    // A file of this disk takes the time its copy on a remote service got, where that keeps its own.
    bool touchAfterUpload = false;
    std::shared_ptr<const void> keptAlive; // what the actions read from, such as a temporary folder
    bool isSynchronization = false; // the synchronize confirmations answer the questions
};

} // namespace chrono_compare::operations
