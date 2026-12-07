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
#include "folders/folder_settings.h"

#include <QHash>
#include <QList>

// --- Version ------------------------------------------------------------
// folder_columns.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QFontMetrics;
class QSettings;

namespace chrono_compare {

// The columns of the folder views: which are shown, and how wide. Name takes what the others leave.
struct FolderColumns
{
    QList<folders::Column> shown{folders::Column::Name, folders::Column::Size, folders::Column::Modified};
    QHash<folders::Column, int> widths{}; // only those the person changed

    static FolderColumns load(const QSettings& settings);
    void save(QSettings& settings) const;

    bool isShown(folders::Column column) const { return shown.contains(column); }
    void setShown(folders::Column column, bool on);

    // The place and width of each shown column in a pane this wide.
    struct Place
    {
        folders::Column column = folders::Column::Name;
        int left = 0;
        int width = 0;
    };
    QList<Place> places(int paneWidth, const QFontMetrics& metrics) const;
    int width(folders::Column column, const QFontMetrics& metrics) const;
};

// In the order they stand.
const QList<folders::Column>& allFolderColumns();
QString folderColumnCaption(folders::Column column);

// What a column shows of an item, and nothing when the side has no item.
QString folderCellText(const folders::FolderNode& node, folders::Side side, folders::Column column);

// 19,176,385, and from a thousand million on 3.76 GB.
QString folderSizeText(qint64 bytes);
QString folderTimeText(qint64 millisecondsSinceEpoch);
// 238 KB, as in the status bar.
QString shortSizeText(qint64 bytes);

} // namespace chrono_compare
