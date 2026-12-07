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

#include "places/item_tree.h"

#include <QDateTime>
#include <QFile>

// --- Version ------------------------------------------------------------
// snapshot_format.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

// Our own snapshot: the listing of a folder, without the contents of its files.
//
// The file: "CCSS", a quint32 version (1), then blocks, each a quint32 length and as many bytes of zlib data as
// qCompress() makes them, and a length of 0 at the end; numbers are big-endian. The blocks unpacked are one stream of
// QDataStream, version Qt_6_8; a block ends between two items:
//   QString folder, qint64 when (milliseconds since 1970, UTC), quint8 flags (1: CRCs, 2: links were followed)
//   items: quint8 kind (SnapshotKind), and unless it is End: QString name, qint64 size, qint64 modified (milliseconds),
//   quint32 permissions, QString owner, QString group, QByteArray target of a link, bool and quint32 CRC-32.
// After a Folder, and after an Archive (a file whose contents are listed), come the items in it and an End.
// The last End is that of the folder itself.
enum class SnapshotKind : quint8 { End = 0, File = 1, Folder = 2, Link = 3, Other = 4, Archive = 5 };

struct SnapshotHeader
{
    QString folder;
    QDateTime when;
    bool hasCrcs = false;
    bool followsLinks = false;
};

// Writes the blocks into an open file; the first failure stays.
class SnapshotWriter
{
public:
    using Write = std::function<FileError(const QByteArray&)>;

    SnapshotWriter(const SnapshotHeader& header, Write write);

    void add(SnapshotKind kind, const PlaceItem& item);
    void end(); // of a folder
    FileError finish();
    const FileError& error() const { return m_error; }

private:
    void flushBlock();
    void put(const QByteArray& bytes);

    Write m_write;
    QByteArray m_block;
    FileError m_error;
};

// Reads all of it, or tells why it cannot be.
FileResult<SnapshotHeader> readSnapshot(const QString& path, ItemTree& tree, const StopRequested& stop);
// Only what stands at its beginning.
FileResult<SnapshotHeader> readSnapshotHeader(const QString& path);

// A snapshot as a place: only to be looked at.
class SnapshotPlace : public Place
{
public:
    static FileResult<std::shared_ptr<Place>> make(const QString& path, const StopRequested& stop);

    PlaceAbilities abilities() const override;
    FileResult<PlaceItem> look(const QString& inside, const StopRequested& stop) override;
    FileResult<std::vector<PlaceItem>> list(const QString& inside, const StopRequested& stop) override;
    FileResult<LocalCopy> fetch(const QString& inside, const StopRequested& stop,
                                const FileProgress& progress) override;
    std::unique_ptr<PlaceEdit> edit(const StopRequested& stop, FileError* error) override;

private:
    QString m_path;
    ItemTree m_tree;
};

} // namespace chrono_compare::places
