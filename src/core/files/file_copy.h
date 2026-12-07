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
#include "files/file_error.h"

#include <functional>
#include <stop_token>

// --- Version ------------------------------------------------------------
// file_copy.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// Bytes done and bytes in all.
using FileProgress = std::function<void(qint64 done, qint64 total)>;

struct FileCopyOptions
{
    bool overwrite = true;
    bool replaceReadOnly = false;
    bool keepTimestamp = true;
    // A symbolic link is copied as a link; otherwise the file it points to is copied.
    bool copyLinkItself = false;
    BackupSettings backup;
};

// Copies one file. The target appears whole or not at all: after a failure or
// a cancel there is no half file, and an existing target is untouched.
// Permissions are kept; the owner is the user's, or that of a replaced target.
FileError copyFile(const QString& source, const QString& target, const FileCopyOptions& options,
                   std::stop_token stop = {}, const FileProgress& progress = {});

} // namespace chrono_compare
