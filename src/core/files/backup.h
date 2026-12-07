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

#include <stop_token>

// --- Version ------------------------------------------------------------
// backup.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// How the backup of abc.txt is named.
enum class BackupNaming {
    TildeExtension,   // abc.~txt
    AppendTilde,      // abc.txt~
    AppendBak,        // abc.txt.bak
    PrependTilde,     // ~abc.txt
    ReplaceExtension, // abc.bak
    BakExtension,     // abc.bak.txt
    OwnFolder,        // abc.txt in the folder chosen for backups
};

struct BackupSettings
{
    bool beforeCopy = false; // before a copy or move overwrites a file
    bool beforeSave = false; // before an edited file is saved
    BackupNaming naming = BackupNaming::TildeExtension;
    QString folder; // for OwnFolder; made when it is not there
};

enum class BackupOccasion { Copy, Save };

QString backupPath(const QString& path, const BackupSettings& settings);
// Copies the file to its backup, if the settings ask for that on this occasion.
// An older backup is replaced. The file itself stays where it is.
FileError makeBackup(const QString& path, const BackupSettings& settings, BackupOccasion occasion,
                     std::stop_token stop = {});

} // namespace chrono_compare
