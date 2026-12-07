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

#include "places/place.h"

#include <QList>
#include <QStringList>

#include <memory>

struct archive;
struct archive_entry;

// --- Version ------------------------------------------------------------
// libarchive_reader.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

// Reads an archive from its beginning to its end, item by item, through libarchive.
class LibarchiveReader
{
public:
    enum class Next { Item, End, Failed };
    enum class Trouble { None, Damaged, NeedsPassword, WrongPassword, Cancelled, TooLarge };

    struct Source
    {
        QStringList files; // more than one: the parts of one archive
        QString path; // for messages
        bool holdsOneFile = false;
        QString oneName; // of that file
        qint64 modified = 0; // for items that have no time
    };

    LibarchiveReader(const Source& source, const std::optional<QString>& password, StopRequested stop);
    ~LibarchiveReader();
    LibarchiveReader(const LibarchiveReader&) = delete;
    LibarchiveReader& operator=(const LibarchiveReader&) = delete;

    Next next();
    qint64 number() const { return m_number; } // of the item that was reached
    archive_entry* entry() const { return m_entry; }
    QString path() const; // as the archive says it
    PlaceItem item() const;
    QString hardLink() const;
    bool isEncrypted() const;
    bool knowsSize() const;

    // The contents of the item, piece by piece: 0 at the end, less than 0 after trouble.
    qint64 read(char* bytes, qint64 count);

    Trouble trouble() const { return m_trouble; }
    FileError error() const;
    bool mayHoldEncrypted() const;
    int format() const;
    QList<int> filters() const;

private:
    struct Input;

    void begin(const std::optional<QString>& password);
    void fail();

    Source m_source;
    StopRequested m_stop;
    std::unique_ptr<Input> m_input;
    archive* m_archive = nullptr;
    archive_entry* m_entry = nullptr;
    qint64 m_number = -1;
    Trouble m_trouble = Trouble::None;
    FileError m_error;
};

FileError passwordError(const QString& path);
FileError damagedArchiveError(const QString& path, const QString& reason = {});
FileError archiveTooLargeError(const QString& path);

} // namespace chrono_compare::places
