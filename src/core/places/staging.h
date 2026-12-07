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

#include "places/place.h"

#include <QTemporaryDir>

// --- Version ------------------------------------------------------------
// staging.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

// A private folder for unpacked files, on the disk of the person's own files rather than in memory. It goes with the
// last who holds it; what an earlier run of the program left behind is removed.
std::shared_ptr<QTemporaryDir> makeStagingFolder();

// A new empty file of its own; its name is ours, never one from an archive.
FileResult<LocalCopy> makeStagedFile();

// Free room on the disk of the staged files, less what has to stay free.
qint64 stagingRoom();

} // namespace chrono_compare::places
