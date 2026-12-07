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

#include "files/file_copy.h"
#include "files/file_error.h"

#include <QByteArray>
#include <QIODevice>
#include <QString>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

// --- Version ------------------------------------------------------------
// place.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Places that change at once, and links that are followed
// v0.2.31: Initial release

namespace chrono_compare::places {

// A place is a folder tree that is not a folder on a disk: an archive, a snapshot, and later a remote service.
// What lies on a disk is reached by the code of files/ and operations/ itself, which turns to a place only when a path
// leads into one; see places.h.
//
// Paths inside a place are relative, separated by /, without a / in front; empty is the place itself. Everything here
// may be called from several threads at once, never from the thread that draws the windows.

enum class ItemType : quint8 { File, Folder, Link, Other };

struct PlaceItem
{
    QString name;
    ItemType type = ItemType::File;
    qint64 size = 0;
    qint64 modified = 0; // milliseconds since 1970, UTC
    quint32 permissions = 0; // the nine bits and the three before them
    QString owner;
    QString group;
    QByteArray linkTarget;
    std::optional<quint32> crc; // when the place knows it without reading

    bool isFolder() const { return type == ItemType::Folder; }
};

// Whether to end early; asked often.
using StopRequested = std::function<bool()>;

// A file on this computer, as long as it is kept.
struct LocalCopy
{
    QString path;
    std::shared_ptr<const void> keptBy;
};

struct PlaceAbilities
{
    bool isWritable = false;
    QString whyNotWritable;
    bool hasContents = true; // false: its files are only listed, as in a snapshot
    bool changesAtOnce = false; // there is nothing to commit, as with a remote service
};

// Changes of a place. Nothing is changed before commit(), and after any failure the place is as it was. Where a place
// can only change one thing at a time, its changes happen at once and commit() has nothing left to do.
class PlaceEdit
{
public:
    virtual ~PlaceEdit() = default;

    // With the changes so far.
    virtual FileResult<PlaceItem> look(const QString& inside) const = 0;
    virtual FileResult<std::vector<PlaceItem>> list(const QString& inside) const = 0;
    virtual FileResult<LocalCopy> fetch(const QString& inside, const StopRequested& stop) = 0;

    virtual FileError makeFolder(const QString& inside) = 0;
    // In the place of what has this name; the item says the time, the permissions, and the target of a link.
    virtual FileError put(const QString& inside, const LocalCopy& content, const PlaceItem& item) = 0;
    virtual FileError putLink(const QString& inside, const PlaceItem& link) = 0;
    virtual FileError remove(const QString& inside) = 0; // a file or an empty folder
    virtual FileError rename(const QString& from, const QString& to, bool mayReplace) = 0;
    virtual FileError setModified(const QString& inside, qint64 modified) = 0;
    virtual FileError setPermissions(const QString& inside, quint32 permissions) = 0;

    virtual FileError commit(const StopRequested& stop, const FileProgress& progress) = 0;
};

class Place
{
public:
    virtual ~Place() = default;

    virtual PlaceAbilities abilities() const = 0;
    virtual FileResult<PlaceItem> look(const QString& inside, const StopRequested& stop) = 0;
    // What a link leads to, where the place can tell.
    virtual FileResult<PlaceItem> lookThrough(const QString& inside, const StopRequested& stop)
    {
        return look(inside, stop);
    }
    virtual FileResult<std::vector<PlaceItem>> list(const QString& inside, const StopRequested& stop) = 0;
    // A copy of a file to work with.
    virtual FileResult<LocalCopy> fetch(const QString& inside, const StopRequested& stop,
                                        const FileProgress& progress) = 0;
    // Reads a file from its beginning to its end; by itself through fetch().
    virtual std::unique_ptr<QIODevice> open(const QString& inside, const StopRequested& stop, FileError* error);
    virtual std::unique_ptr<PlaceEdit> edit(const StopRequested& stop, FileError* error) = 0;
};

FileError placeError(const QString& path, const QString& reason);

// Reads a local copy and keeps it as long.
std::unique_ptr<QIODevice> openLocalCopy(const LocalCopy& copy, FileError* error);

} // namespace chrono_compare::places
