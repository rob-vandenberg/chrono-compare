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

#include "foldermerge/merge_filters.h"

#include "foldermerge/merge_command_ids.h"

// --- Version ------------------------------------------------------------
// merge_filters.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

using folders::MergeDisplayFilter;

QString MergeFilterChoice::commandId() const
{
    return merge_command_ids::show.arg(static_cast<int>(filter));
}

bool MergeFilterChoice::isOfChanges() const
{
    return filter != MergeDisplayFilter::All && filter != MergeDisplayFilter::Unchanged
        && filter != MergeDisplayFilter::None;
}

const QList<MergeFilterChoice>& mergeFilterChoices()
{
    static const QList<MergeFilterChoice> choices{
        {MergeDisplayFilter::All, QT_TRANSLATE_NOOP("Commands", "Show &All"),
         QT_TRANSLATE_NOOP("Commands", "Uses no display filter on either side."), "filter-all"},
        {MergeDisplayFilter::Changes, QT_TRANSLATE_NOOP("Commands", "Show C&hanges"),
         QT_TRANSLATE_NOOP("Commands", "Shows left add, right add, left delete, right delete, left change, right "
                                       "change and conflict items."),
         "filter-differences"},
        {MergeDisplayFilter::Conflicts, QT_TRANSLATE_NOOP("Commands", "Show Co&nflicts"),
         QT_TRANSLATE_NOOP("Commands", "Shows conflict items."), "merge-filter-conflicts"},
        {MergeDisplayFilter::LeftChanges, QT_TRANSLATE_NOOP("Commands", "Show &Left Changes"),
         QT_TRANSLATE_NOOP("Commands", "Shows left add, left delete, and left change items."), "merge-filter-left"},
        {MergeDisplayFilter::RightChanges, QT_TRANSLATE_NOOP("Commands", "Show &Right Changes"),
         QT_TRANSLATE_NOOP("Commands", "Shows right add, right delete, and right change items."),
         "merge-filter-right"},
        {MergeDisplayFilter::Mergeable, QT_TRANSLATE_NOOP("Commands", "Show &Mergeable"),
         QT_TRANSLATE_NOOP("Commands", "Shows same change and difference change items."), "merge-filter-mergeable"},
        {MergeDisplayFilter::Unchanged, QT_TRANSLATE_NOOP("Commands", "Show &Unchanged"),
         QT_TRANSLATE_NOOP("Commands", "Shows unchanged items."), "filter-same"},
        {MergeDisplayFilter::None, QT_TRANSLATE_NOOP("Commands", "Show None"),
         QT_TRANSLATE_NOOP("Commands", "Hides all files."), "filter-none"},
    };
    return choices;
}

} // namespace chrono_compare
