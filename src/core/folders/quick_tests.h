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

#include "folder_settings.h"

// --- Version ------------------------------------------------------------
// quick_tests.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// What the tests that read no file say of two items.
struct QuickResult
{
    bool same = true;
    bool timestampsDiffer = false; // not only because of the hour differences that are ignored
    qint8 newer = 0;               // -1: the first is newer, 1: the second is
};

QuickResult quickTests(const FolderEntry &first, const FolderEntry &second, const ComparisonSettings &settings);

// Whether the contents still have to be compared after the quick tests.
bool needsContents(const QuickResult &quick, const ComparisonSettings &settings);

} // namespace chrono_compare::folders
