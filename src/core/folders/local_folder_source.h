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

#include "folder_source.h"

// --- Version ------------------------------------------------------------
// local_folder_source.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// A base folder on this computer.
class LocalFolderSource : public FolderSource
{
public:
    explicit LocalFolderSource(const QString &path);

    QString displayName() const override { return path_; }
    FolderListing list(const QByteArray &folder, bool followLinks, const JobToken &token) const override;
    std::unique_ptr<QIODevice> open(const QByteArray &path, QString *error) const override;

private:
    QByteArray absolute(const QByteArray &relative) const;

    QString path_;
    QByteArray base_;
};

} // namespace chrono_compare::folders
