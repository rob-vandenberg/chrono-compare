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

#include "frame/session_record.h"

#include <functional>

// --- Version ------------------------------------------------------------
// dropped_paths.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

// Says which kind of file session fits files; the file formats put theirs here. Called off the GUI thread.
using FileSessionTypeChooser = std::function<SessionType(const QStringList& paths)>;

// The session that fits dropped files and folders: folders are compared as
// folders, three of a kind are merged, a patch alone is shown as a patch, and
// a file dropped with a folder is compared with the file of that name in it.
// Looks at the disk, so never on the GUI thread.
SessionRecord sessionForPaths(QStringList paths, const FileSessionTypeChooser& chooseFileType);

} // namespace chrono_compare
