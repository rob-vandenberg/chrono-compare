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


#include "places/archive_child.h"

#include <QHash>

#include <chm_lib.h>

#include <memory>
#include <vector>

// --- Version ------------------------------------------------------------
// archive_child_chm.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr LONGINT64 pieceSize = 64 * 1024;

struct Units
{
    std::vector<chmUnitInfo> all;

    static int add(chmFile*, chmUnitInfo* unit, void* context)
    {
        static_cast<Units*>(context)->all.push_back(*unit);
        return CHM_ENUMERATOR_CONTINUE;
    }
};

bool extract(chmFile* file, chmUnitInfo unit, quint32 number, ChildOutput& out)
{
    if (!out.beginFile(number, unit.length)) {
        return false;
    }
    std::vector<unsigned char> piece(static_cast<std::size_t>(pieceSize));
    for (LONGUINT64 at = 0; at < unit.length;) {
        const LONGINT64 wanted = std::min<LONGINT64>(pieceSize, LONGINT64(unit.length - at));
        const LONGINT64 got = chm_retrieve_object(file, &unit, piece.data(), at, wanted);
        if (got <= 0 || !out.bytes(piece.data(), quint64(got))) {
            return false;
        }
        at += LONGUINT64(got);
    }
    return true;
}

} // namespace

ArchiveChildEnd readChm(const QByteArray& path, const QList<quint32>& numbers, bool extracts, ChildOutput& out)
{
    const std::unique_ptr<chmFile, decltype(&chm_close)> file(chm_open(path.constData()), &chm_close);
    Units units;
    if (!file
        || !chm_enumerate(file.get(), CHM_ENUMERATE_NORMAL | CHM_ENUMERATE_FILES | CHM_ENUMERATE_DIRS, &Units::add,
                          &units)) {
        return ArchiveChildEnd::Damaged;
    }
    if (extracts) {
        for (const quint32 number : numbers) {
            if (number >= units.all.size() || !extract(file.get(), units.all[number], number, out)) {
                return ArchiveChildEnd::Damaged;
            }
        }
        return ArchiveChildEnd::Good;
    }
    for (std::size_t i = 0; i < units.all.size(); ++i) {
        ChildItem item;
        item.path = QString::fromUtf8(units.all[i].path);
        item.isFolder = item.path.endsWith(QLatin1Char('/'));
        item.size = item.isFolder ? 0 : qint64(units.all[i].length);
        item.permissions = item.isFolder ? 0755 : 0644;
        item.number = quint32(i);
        out.item(item);
    }
    return out.finishList() ? ArchiveChildEnd::Good : ArchiveChildEnd::Damaged;
}

} // namespace chrono_compare::places
