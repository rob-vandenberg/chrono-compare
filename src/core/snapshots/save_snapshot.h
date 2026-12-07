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

#include "files/file_error.h"
#include "folders/folder_settings.h"
#include "folders/job_token.h"

#include <QStringList>

#include <functional>

// --- Version ------------------------------------------------------------
// save_snapshot.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare {

// What the Save Snapshot dialog says.
struct SnapshotRequest
{
    QString folder;
    QString target;
    bool crcs = false;
    bool archiveContents = false;
    bool emptyFolders = true; // also those of which everything is filtered out
    bool linkTargets = false; // what symbolic links point to, in the place of the links
    // The filters of the folder session; none: everything.
    std::optional<folders::FolderSettings> filters;
};

struct SnapshotResult
{
    FileError error; // set: there is no snapshot
    qint64 items = 0;
    QStringList problems; // what could not be read and is left out, or is in it without its CRC
};

// On a worker thread. The snapshot appears whole or not at all.
SnapshotResult saveSnapshot(const SnapshotRequest& request, const folders::JobToken& token,
                            const std::function<void(qint64 items, const QString& current)>& progress);

} // namespace chrono_compare
