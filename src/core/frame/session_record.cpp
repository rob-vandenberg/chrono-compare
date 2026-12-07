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

#include "frame/session_record.h"

#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// session_record.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

// Written out rather than asked from the file system: a title never waits for a disk.
QString lastPart(QString path)
{
    while (path.size() > 1 && path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }
    return path == QLatin1String("/") ? path : path.section(QLatin1Char('/'), -1);
}

} // namespace

QString sessionTitle(const SessionRecord& record)
{
    if (!record.name.isEmpty()) {
        return record.name;
    }
    const QString left = record.paths.isEmpty() ? QString() : lastPart(record.paths.at(0));
    const QString right = record.paths.size() < 2 ? QString() : lastPart(record.paths.at(1));
    if (left.isEmpty() && right.isEmpty()) {
        return sessionTypeCaption(record.type);
    }
    if (left == right || right.isEmpty()) {
        return left;
    }
    return left.isEmpty() ? right : QStringLiteral("%1 <--> %2").arg(left, right);
}

} // namespace chrono_compare
