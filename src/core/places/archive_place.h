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

#include "files/file_stamp.h"
#include "places/archive_child_client.h"
#include "places/item_tree.h"
#include "places/libarchive_reader.h"

#include <QHash>
#include <QSet>

#include <memory>
#include <mutex>

// --- Version ------------------------------------------------------------
// archive_place.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

// How an archive was packed, as far as a new one has to be packed the same way.
struct ArchivePacking
{
    int format = 0; // of libarchive
    QList<int> filters; // the outermost first
    bool holdsOneFile = false;
};

// What an archive holds. The tree never changes: an archive that changed is opened anew.
struct ArchiveContents
{
    ItemTree tree;
    QSet<qint64> outside; // the numbers of items that are not in the tree, because of their names
    ArchivePacking packing;
    FileStamp stamp; // of the archive, when it was read
};

// An archive as a place.
class ArchivePlace : public Place
{
public:
    // path: how the person knows the archive, also one inside another; file: where it is on this computer. Nothing is
    // read yet.
    ArchivePlace(const QString& path, const LocalCopy& file, const QString& typeId, bool holdsOneFile);

    PlaceAbilities abilities() const override;
    FileResult<PlaceItem> look(const QString& inside, const StopRequested& stop) override;
    FileResult<std::vector<PlaceItem>> list(const QString& inside, const StopRequested& stop) override;
    FileResult<LocalCopy> fetch(const QString& inside, const StopRequested& stop,
                                const FileProgress& progress) override;
    std::unique_ptr<QIODevice> open(const QString& inside, const StopRequested& stop, FileError* error) override;
    std::unique_ptr<PlaceEdit> edit(const StopRequested& stop, FileError* error) override;

    const QString& path() const { return m_path; }
    const QString& typeId() const { return m_typeId; }
    bool isNested() const { return m_file.keptBy != nullptr; }
    LibarchiveReader::Source source() const;

private:
    enum class Reader { Libarchive, Chm, Wim, SevenZip };

    struct Attempt
    {
        bool isOver = true;
        FileError error;
    };
    using Extract = std::function<Attempt(const std::optional<QString>& password)>;

    FileError load(const StopRequested& stop);
    FileError read(const StopRequested& stop);
    Attempt readByLibarchive(const std::optional<QString>& password, const StopRequested& stop,
                             ArchiveContents& contents);
    Attempt readByChild(const std::optional<QString>& password, const StopRequested& stop, ArchiveContents& contents);
    FileError withPassword(const StopRequested& stop, const Extract& attempt);
    Attempt afterTrouble(LibarchiveReader::Trouble trouble, const FileError& error) const;
    Attempt afterTrouble(ChildTrouble trouble) const;
    ArchiveChildJob childJob(const std::optional<QString>& password, const StopRequested& stop) const;

    // The item that holds the contents: the other end of a hard link.
    const TreeNode* contentsOf(const QString& inside, FileError& error) const;
    Attempt extract(const QHash<qint64, PlaceItem>& wanted, const std::optional<QString>& password,
                    const StopRequested& stop, const FileProgress& progress, QHash<qint64, LocalCopy>& copies) const;
    Attempt extractByChild(const QHash<qint64, PlaceItem>& wanted, const std::optional<QString>& password,
                           const StopRequested& stop, QHash<qint64, LocalCopy>& copies) const;
    bool isRandomAccess() const;
    QStringList parts() const;

    const QString m_path;
    const LocalCopy m_file;
    const QString m_typeId;
    const bool m_holdsOneFile;

    mutable std::timed_mutex m_loading;
    mutable std::mutex m_state; // of what is below
    std::shared_ptr<const ArchiveContents> m_contents;
    Reader m_reader = Reader::Libarchive;
    std::optional<QString> m_password;

    std::timed_mutex m_extracting;
    QHash<qint64, LocalCopy> m_copies; // kept as long as the place
    struct Held
    {
        QString path;
        std::weak_ptr<const void> keptBy;
    };
    QHash<qint64, Held> m_held; // as long as somebody uses them
    int m_extractions = 0;
};

} // namespace chrono_compare::places
