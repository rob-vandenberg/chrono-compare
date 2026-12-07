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

#include "folders/folder_node.h"

#include <QColor>
#include <QList>
#include <QPalette>

// --- Version ------------------------------------------------------------
// folder_colors.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: The colors as a list
// v0.0.10: Initial release

class QSettings;

namespace chrono_compare {

// The colors of the folder views. The options keep changed ones under folder-colors/<name>.
struct FolderColorScheme
{
    QColor text;
    QColor background;
    QColor stripe;
    QColor folderInfo;     // sizes and dates of folders
    QColor selection;
    QColor currentLine;
    QColor border;
    QColor logBackground;
    QColor filteredOut;
    QColor unknown;
    QColor same;
    QColor orphan;
    QColor older;
    QColor newer;
    QColor different;
    QColor leftChange;     // merge
    QColor rightChange;
    QColor mergeable;
    QColor conflict;
    QColor notScanned;
    bool useStripes = true;
    bool colorFolders = true;

    static FolderColorScheme standard(const QPalette& palette);
    // The standard ones for a light or a dark theme, with what the person changed.
    static FolderColorScheme load(const QSettings& settings, const QPalette& palette);

    // The color of a file on one side.
    QColor fileColor(const folders::FolderNode& node, folders::Side side, const folders::ViewSettings& view) const;
};

// A color the person can change.
struct FolderColorElement
{
    const char* name = "";    // in the options
    const char* caption = ""; // in the context of FolderViewsSection
    QColor FolderColorScheme::*color = nullptr;
};
const QList<FolderColorElement>& folderColorElements();

} // namespace chrono_compare
