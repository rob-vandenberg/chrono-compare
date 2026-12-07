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

#include <QByteArray>
#include <QString>

#include <array>
#include <optional>

// --- Version ------------------------------------------------------------
// folder_entry.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Archives
// v0.0.3: Initial release

namespace chrono_compare::folders {

// The sides of a comparison. Center is the common ancestor of a Folder Merge.
enum class Side : quint8 { Left = 0, Right = 1, Center = 2 };
inline constexpr std::size_t sideCount = 3;
inline constexpr std::array<Side, sideCount> allSides{Side::Left, Side::Right, Side::Center};

template<typename Value>
using PerSide = std::array<Value, sideCount>;

inline constexpr std::size_t index(Side side)
{
    return static_cast<std::size_t>(side);
}

enum class EntryType : quint8 { File, Folder, SymbolicLink, Fifo, Socket, BlockDevice, CharacterDevice };

// What makes a folder the same folder, however it was reached.
struct FolderIdentity
{
    quint64 device = 0;
    quint64 number = 0;

    bool isKnown() const { return device != 0 || number != 0; }
    bool operator==(const FolderIdentity &) const = default;
};

// One item of one side, as the folder says it is.
struct FolderEntry
{
    QString name;
    QByteArray rawName; // only when the name on disk is not valid UTF-8
    QByteArray flatFolder; // the folder it lies in, only when the folder structure is ignored
    QByteArray linkTarget;
    QString owner;
    QString group;
    QString error; // why the item could not be examined
    qint64 size = 0;
    qint64 modified = 0; // milliseconds since 1970, UTC
    FolderIdentity identity;
    quint32 mode = 0;
    quint32 ownerId = 0;
    quint32 groupId = 0;
    std::optional<quint32> crc; // once it was calculated, or when the place knows it
    EntryType type = EntryType::File;
    bool isLink = false; // a symbolic link, or reached through one
    bool hasContents = true; // false: it is only listed, as in a snapshot
    bool isArchive = false; // a file that can be opened as a folder; it is one when its type says so

    bool isFolder() const { return type == EntryType::Folder; }
    QByteArray nameOnDisk() const { return rawName.isEmpty() ? name.toUtf8() : rawName; }

    // Whether what was learned from the contents still holds.
    bool isSameVersionAs(const FolderEntry &other) const
    {
        return type == other.type && size == other.size && modified == other.modified
               && linkTarget == other.linkTarget && identity == other.identity && error == other.error;
    }
};

} // namespace chrono_compare::folders
