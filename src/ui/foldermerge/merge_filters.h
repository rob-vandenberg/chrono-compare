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

#include "folders/folder_view.h"
#include "frame/command.h"

#include <QList>

// --- Version ------------------------------------------------------------
// merge_filters.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

// A display filter of a merge as its command shows it.
struct MergeFilterChoice
{
    folders::MergeDisplayFilter filter = folders::MergeDisplayFilter::All;
    const char* caption = "";
    const char* description = "";
    const char* icon = "";

    QString commandId() const;
    // Not All, Unchanged or None: one of the toolbar's Diffs.
    bool isOfChanges() const;
};

// In the order of the View menu.
const QList<MergeFilterChoice>& mergeFilterChoices();

} // namespace chrono_compare
