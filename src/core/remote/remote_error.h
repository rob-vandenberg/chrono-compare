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

#include "files/file_error.h"
#include "places/place.h"

#include <QString>

// --- Version ------------------------------------------------------------
// remote_error.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// What went wrong with a service, in plain words.
struct RemoteText
{
    static QString cannotFindServer(const QString& server);
    static QString cannotConnect(const QString& server);
    static QString noAnswer(const QString& server);
    static QString connectionLost();
    static QString loginRefused();
    static QString loginNotGiven();
    static QString notTrusted();
    static QString noEncryption();
    static QString notWhole();
    static QString cannotSetTime();
    static QString cannotSetPermissions();
    static QString cannotMakeLinks();
    static QString cannotChange();
    static QString cannotRenameFolder();
    static QString tooManyItems();
    static QString unreadableAnswer();
    static QString keptUnder(const QString& name);
    static QString serverSaid(const QString& words);
};

FileError remoteError(const QString& reason);
FileError cancelled();
inline bool isCancelled(const FileError& error)
{
    return error.kind == FileErrorKind::Cancelled;
}

// When the program ends, whatever still runs gives up.
void setEnding(bool isEnding);
bool shouldStop(const places::StopRequested& stop);

// One line, without control characters, not too long: what a server says is shown to the person.
QString plainWords(const QByteArray& said);

// What the server sent may not be a name of a file, such as "..": it is left out.
bool isSafeName(const QString& name);

} // namespace chrono_compare::remote
