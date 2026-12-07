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

#include <QList>
#include <QString>

// --- Version ------------------------------------------------------------
// session_type.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

// Every kind of view a tab can hold. Home is the view that starts the others.
enum class SessionType {
    Home,
    FolderCompare,
    FolderMerge,
    FolderSync,
    TextCompare,
    TextMerge,
    HexCompare,
    MediaCompare,
    PictureCompare,
    TableCompare,
    TextEdit,
    TextPatch,
};

// Every type, Home first.
const QList<SessionType>& allSessionTypes();

// The types a new session is started from and defaults are kept for, in the
// order of the menu and the large buttons.
const QList<SessionType>& newSessionTypes();

// The name used in settings and in the names of icon files: "folder-compare".
QString sessionTypeId(SessionType type);

// What the person reads: "Folder Compare".
QString sessionTypeCaption(SessionType type);

// The icon's name, without folder and ending.
QString sessionTypeIconName(SessionType type);

bool isFolderSessionType(SessionType type);

} // namespace chrono_compare
