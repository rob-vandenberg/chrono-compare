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

#include <QFile>
#include <QTemporaryDir>

// --- Version ------------------------------------------------------------
// own_folders.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

// Folders of a test's own for what the program keeps, gone with it: nothing of the person's is read, nothing is left
// behind (OR-11).
struct OwnFolders
{
    OwnFolders()
    {
        for (const char* name : {"XDG_CACHE_HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME"}) {
            qputenv(name, QFile::encodeName(folder.filePath(QString::fromLatin1(name))));
        }
    }

    QTemporaryDir folder{};
};
