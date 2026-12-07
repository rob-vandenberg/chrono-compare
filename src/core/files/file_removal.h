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

// --- Version ------------------------------------------------------------
// file_removal.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// Moves a file, a symbolic link (not what it points to) or a folder with all
// it holds to the trash. Where there is no trash it fails and nothing is removed.
FileError moveToTrash(const QString& path);

// Removes a file, a symbolic link (not what it points to) or an empty folder for good.
FileError deletePermanently(const QString& path);

} // namespace chrono_compare
