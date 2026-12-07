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

#include "places/archive_place.h"

// --- Version ------------------------------------------------------------
// archive_edit.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

// Changes of an archive. commit() makes the archive anew beside the old one, reads it back, compares it with what it
// has to hold, and only then puts it in the place of the old one, in one step.
class ArchiveEdit : public PlaceEdit
{
public:
    ArchiveEdit(ArchivePlace& place, std::shared_ptr<const ArchiveContents> contents);

    // An archive that is not there yet; null when archives of this kind cannot be written.
    static std::unique_ptr<ArchiveEdit> ofNew(const QString& path, const QString& typeId);
    static bool canMake(const QString& typeId);

    FileResult<PlaceItem> look(const QString& inside) const override;
    FileResult<std::vector<PlaceItem>> list(const QString& inside) const override;
    FileResult<LocalCopy> fetch(const QString& inside, const StopRequested& stop) override;
    FileError makeFolder(const QString& inside) override;
    FileError put(const QString& inside, const LocalCopy& content, const PlaceItem& item) override;
    FileError putLink(const QString& inside, const PlaceItem& link) override;
    FileError remove(const QString& inside) override;
    FileError rename(const QString& from, const QString& to, bool mayReplace) override;
    FileError setModified(const QString& inside, qint64 modified) override;
    FileError setPermissions(const QString& inside, quint32 permissions) override;
    FileError commit(const StopRequested& stop, const FileProgress& progress) override;

private:
    struct Expected;
    class Output;

    ArchiveEdit() = default;

    FileError checkName(const QString& inside) const;
    FileError replaceNode(const QString& inside, const LocalCopy& content, const PlaceItem& item);
    TreeNode* changeable(const QString& inside, FileError& error);
    FileError checkHardLinks() const;
    FileError writeAll(Output& output, const StopRequested& stop);
    FileError verify(const QString& file, std::vector<Expected> expected, const StopRequested& stop) const;
    QString absolute(const QString& inside) const;

    ArchivePlace* m_place = nullptr; // kept by whoever holds this; none for a new archive
    std::shared_ptr<const ArchiveContents> m_old;
    QString m_path;
    ArchivePacking m_packing;
    ItemTree m_tree;
    bool m_isNested = false;
};

} // namespace chrono_compare::places
