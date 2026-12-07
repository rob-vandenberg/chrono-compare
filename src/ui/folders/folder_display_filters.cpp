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

#include "folders/folder_display_filters.h"

#include "folders/folder_command_ids.h"

// --- Version ------------------------------------------------------------
// folder_display_filters.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

QString FolderDisplayFilter::commandId() const
{
    return folder_command_ids::showFilter.arg(static_cast<int>(filter));
}

QString FolderStatusToggle::commandId() const
{
    return folder_command_ids::toggleStatus.arg(number);
}

QString FolderStructureChoice::commandId() const
{
    return folder_command_ids::structure.arg(static_cast<int>(structure));
}

const QList<FolderDisplayFilter>& folderDisplayFilters()
{
    using Mode = DisplayFilterMode;
    static const QList<FolderDisplayFilter> filters{
        {DisplayFilter::All, QT_TRANSLATE_NOOP("Commands", "Show &All"),
         QT_TRANSLATE_NOOP("Commands", "Uses no display filter on either side."), "filter-all",
         QT_TRANSLATE_NOOP("Commands", "All"), 100, {Mode::DropDown, Mode::Favorites}},
        {DisplayFilter::Differences, QT_TRANSLATE_NOOP("Commands", "Show &Differences"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches, based on file status, from both sides."),
         "filter-differences", QT_TRANSLATE_NOOP("Commands", "Diffs"), 109, {Mode::Favorites}},
        {DisplayFilter::Same, QT_TRANSLATE_NOOP("Commands", "Show &Same"),
         QT_TRANSLATE_NOOP("Commands", "Filters out older, newer or different, and orphans from both sides."),
         "filter-same", QT_TRANSLATE_NOOP("Commands", "Same"), 120, {Mode::DropDown, Mode::Favorites}},
        {DisplayFilter::NoOrphans, QT_TRANSLATE_NOOP("Commands", "Show No Orphans"),
         QT_TRANSLATE_NOOP("Commands", "Filters out orphans from both sides."), "filter-no-orphans",
         QT_TRANSLATE_NOOP("Commands", "No Orphans"), 121, {Mode::Favorites}},
        {DisplayFilter::DifferencesNoOrphans, QT_TRANSLATE_NOOP("Commands", "Show Differences but No Orphans"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches and orphans from both sides."),
         "filter-differences-no-orphans", QT_TRANSLATE_NOOP("Commands", "Diffs No Orphans"), 122, {Mode::Favorites}},
        {DisplayFilter::Orphans, QT_TRANSLATE_NOOP("Commands", "Show &Orphans"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches, older, and newer or different from both sides."),
         "filter-orphans", QT_TRANSLATE_NOOP("Commands", "Orphans"), 123, {Mode::Favorites}},
        {DisplayFilter::LeftNewer, QT_TRANSLATE_NOOP("Commands", "Show Left Newer"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches, orphans, older on left (newer or different on right) "
                                       "from both sides."),
         "filter-left-newer", QT_TRANSLATE_NOOP("Commands", "Left Newer"), 124, {Mode::Favorites}},
        {DisplayFilter::RightNewer, QT_TRANSLATE_NOOP("Commands", "Show Right Newer"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches, orphans, newer or different on left (older on right) "
                                       "from both sides."),
         "filter-right-newer", QT_TRANSLATE_NOOP("Commands", "Right Newer"), 125, {Mode::Favorites}},
        {DisplayFilter::LeftNewerAndOrphans, QT_TRANSLATE_NOOP("Commands", "Show Left Newer and Left Orphans"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches and older on left (newer or different on right) from "
                                       "both sides and orphans on the right side."),
         "filter-left-newer-orphans", QT_TRANSLATE_NOOP("Commands", "Left"), 126, {Mode::Favorites}},
        {DisplayFilter::RightNewerAndOrphans, QT_TRANSLATE_NOOP("Commands", "Show Right Newer and Right Orphans"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches and newer or different on left (older on right) from "
                                       "both sides and orphans from the left side."),
         "filter-right-newer-orphans", QT_TRANSLATE_NOOP("Commands", "Right"), 127, {Mode::Favorites}},
        {DisplayFilter::LeftOrphans, QT_TRANSLATE_NOOP("Commands", "Show &Left Orphans"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches, older, and newer or different from both sides and "
                                       "orphans on the right side."),
         "filter-left-orphans", QT_TRANSLATE_NOOP("Commands", "Left Orphans"), 128, {Mode::Favorites}},
        {DisplayFilter::RightOrphans, QT_TRANSLATE_NOOP("Commands", "Show &Right Orphans"),
         QT_TRANSLATE_NOOP("Commands", "Filters out matches, older, and newer or different from both sides and "
                                       "orphans on the left side."),
         "filter-right-orphans", QT_TRANSLATE_NOOP("Commands", "Right Orphans"), 129, {Mode::Favorites}},
        {DisplayFilter::None, QT_TRANSLATE_NOOP("Commands", "Show None"),
         QT_TRANSLATE_NOOP("Commands", "Hides all files. Useful in conjunction with Always Show Folders to copy "
                                       "folder structures."),
         "filter-none", QT_TRANSLATE_NOOP("Commands", "None"), 130, {}},
    };
    return filters;
}

const QList<FolderStatusToggle>& folderStatusToggles()
{
    static const QList<FolderStatusToggle> toggles{
        {QT_TRANSLATE_NOOP("Commands", "Same"), "toggle-same", {ItemStatus::Same}, 0},
        {QT_TRANSLATE_NOOP("Commands", "Left Orphans"), "toggle-left-orphan", {ItemStatus::LeftOrphan}, 1},
        {QT_TRANSLATE_NOOP("Commands", "Right Orphans"), "toggle-right-orphan", {ItemStatus::RightOrphan}, 2},
        {QT_TRANSLATE_NOOP("Commands", "Left Newer"), "toggle-left-newer", {ItemStatus::LeftNewer}, 3},
        {QT_TRANSLATE_NOOP("Commands", "Right Newer"), "toggle-right-newer", {ItemStatus::RightNewer}, 4},
        {QT_TRANSLATE_NOOP("Commands", "Different"),
         "toggle-different",
         {ItemStatus::Different, ItemStatus::Unknown, ItemStatus::Error},
         5},
    };
    return toggles;
}

const QList<FolderStructureChoice>& folderStructureChoices()
{
    static const QList<FolderStructureChoice> choices{
        {FolderStructure::AlwaysShowFolders, QT_TRANSLATE_NOOP("Commands", "Always Show Folders"),
         QT_TRANSLATE_NOOP("Commands", "Shows all folders, except those excluded by file filters."),
         "structure-always"},
        {FolderStructure::FilesAndStructure, QT_TRANSLATE_NOOP("Commands", "Compare Files and Folder Structure"),
         QT_TRANSLATE_NOOP("Commands", "Shows folders containing files or folders that match the current display "
                                       "filter. Orphan folders will follow the same filtering rules as orphan files."),
         "structure-compare"},
        {FolderStructure::OnlyFiles, QT_TRANSLATE_NOOP("Commands", "Only Compare Files"),
         QT_TRANSLATE_NOOP("Commands", "Shows only folders containing files to be shown."), "structure-files"},
        {FolderStructure::IgnoreStructure, QT_TRANSLATE_NOOP("Commands", "Ignore Folder Structure"),
         QT_TRANSLATE_NOOP("Commands", "Compares filenames regardless of which subfolder they may be in."),
         "structure-ignore"},
    };
    return choices;
}

} // namespace chrono_compare
