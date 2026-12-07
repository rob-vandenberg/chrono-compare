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
#include "files/file_copy.h"

#include <stop_token>

// --- Version ------------------------------------------------------------
// item_transfer.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

struct TransferOptions
{
    bool overwrite = false;
    bool replaceReadOnly = false;
    bool followLinks = false;
    BackupSettings backup;
};

// Copies a file or a link. A link at the target is replaced, never written
// through, unless links are followed.
FileError copyItem(const QString& source, const QString& target, const TransferOptions& options,
                   std::stop_token stop, const FileProgress& progress);

// Renames, or on another disk copies, compares the copy with the source, and
// only then removes the source. After any failure the source is there.
FileError moveItem(const QString& source, const QString& target, const TransferOptions& options,
                   std::stop_token stop, const FileProgress& progress);

// Swaps two files or links. After any failure both contents are there.
FileError exchangeItems(const QString& first, const QString& second, std::stop_token stop,
                        const FileProgress& progress);

// The part of a move between disks; on its own for the tests.
FileError moveByCopying(const QString& source, const QString& target, const TransferOptions& options,
                        std::stop_token stop, const FileProgress& progress);
// The way to exchange where the file system cannot do it in one step.
FileError exchangeByCopying(const QString& first, const QString& second, std::stop_token stop,
                            const FileProgress& progress);

} // namespace chrono_compare::operations
