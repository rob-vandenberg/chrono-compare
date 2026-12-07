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

#include <QtGlobal>

#include <initializer_list>

// --- Version ------------------------------------------------------------
// item_status.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// The result of one line of the comparison.
enum class ItemStatus : quint8 {
    Unknown, // not compared yet, or not comparable
    Error,   // could not be examined or read
    // Two sides
    Same,
    LeftNewer,
    RightNewer,
    Different,
    LeftOrphan,
    RightOrphan,
    // Merge
    Unchanged,
    LeftAdd,
    RightAdd,
    LeftDelete,
    RightDelete,
    LeftChange,
    RightChange,
    SameChange,      // both sides changed it, in the same way
    MergeableChange, // both sides changed it, and the changes can be put together
    Conflict
};
inline constexpr std::size_t itemStatusCount = 18;

inline constexpr std::size_t index(ItemStatus status)
{
    return static_cast<std::size_t>(status);
}

class StatusSet
{
public:
    constexpr StatusSet() = default;
    constexpr StatusSet(std::initializer_list<ItemStatus> statuses)
    {
        for (const ItemStatus status : statuses)
            insert(status);
    }

    static constexpr StatusSet all()
    {
        StatusSet set;
        set.bits_ = (quint32(1) << itemStatusCount) - 1;
        return set;
    }

    constexpr void insert(ItemStatus status) { bits_ |= bit(status); }
    constexpr void remove(ItemStatus status) { bits_ &= ~bit(status); }
    constexpr bool contains(ItemStatus status) const { return (bits_ & bit(status)) != 0; }
    constexpr bool isAll() const { return *this == all(); }
    constexpr bool operator==(const StatusSet &) const = default;

private:
    static constexpr quint32 bit(ItemStatus status) { return quint32(1) << index(status); }

    quint32 bits_ = 0;
};

} // namespace chrono_compare::folders
