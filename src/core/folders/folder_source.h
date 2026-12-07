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

#include "folder_entry.h"
#include "job_token.h"

#include <QIODevice>

#include <memory>
#include <vector>

// --- Version ------------------------------------------------------------
// folder_source.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

struct FolderListing
{
    std::vector<FolderEntry> entries;
    FolderIdentity identity;
    QString error; // set: the listing is not whole and must not be used
};

// A base folder: on disk, or later an archive, a snapshot or a remote place. Called from several threads at once.
// Paths are relative to the base folder, in the bytes of the place itself, separated by /; empty is the base folder.
class FolderSource
{
public:
    virtual ~FolderSource() = default;

    virtual QString displayName() const = 0;
    virtual FolderListing list(const QByteArray &folder, bool followLinks, const JobToken &token) const = 0;

    // Opens a file to be read; nothing, and the reason, when it cannot be.
    virtual std::unique_ptr<QIODevice> open(const QByteArray &path, QString *error) const = 0;
};

} // namespace chrono_compare::folders
