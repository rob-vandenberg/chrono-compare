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

#include "places/archive_child.h"

#include <QByteArray>
#include <QList>

#include <vector>

// --- Version ------------------------------------------------------------
// archive_child_client.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

enum class ChildTrouble { None, Damaged, NeedsPassword, WrongPassword, Cancelled, TooLarge };

// Has a child read an archive, and waits for it; on a worker thread.
struct ArchiveChildJob
{
    ArchiveChildKind kind = ArchiveChildKind::SevenZip;
    QString file;
    std::optional<QString> password;
    StopRequested stop;

    ChildTrouble list(std::vector<ChildItem>& items) const;

    // What to do with each file that comes; false ends it all.
    struct Sink
    {
        std::function<bool(quint32 number, qint64 size)> begin;
        std::function<bool(const QByteArray& bytes)> bytes;
        std::function<bool()> end;
    };
    ChildTrouble extract(const QList<quint32>& numbers, const Sink& sink) const;

private:
    ChildTrouble run(const char* action, const QList<quint32>& numbers,
                     const std::function<bool(const QByteArray& bytes)>& take) const;
};

} // namespace chrono_compare::places
