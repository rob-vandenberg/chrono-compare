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

#include <QList>

#include <vector>

// --- Version ------------------------------------------------------------
// name_alignment.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// One line: the place of its item in the list of each side, or -1.
using AlignedLine = PerSide<int>;

struct AlignmentInput
{
    PerSide<const std::vector<FolderEntry> *> entries{}; // nothing for a side that is not there
    ComparisonSettings settings;
    QList<AlignmentOverride> overrides;
    QString folder;    // the folder on the left side, relative to the base folder
    bool flat = false; // the items come from several folders
};

// Lines up the items of two or three folders by name: folders with folders, and everything else with everything else.
// Alignment overrides go first, then the same name, then the same name but for case, Unicode form and extension.
std::vector<AlignedLine> alignNames(const AlignmentInput &input);

} // namespace chrono_compare::folders
