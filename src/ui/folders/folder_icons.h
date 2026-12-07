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

#include "folders/folder_colors.h"
#include "folders/folder_view.h"

#include <QHash>
#include <QPixmap>

// --- Version ------------------------------------------------------------
// folder_icons.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: The icon of an archive
// v0.0.10: Initial release

namespace chrono_compare {

// The color of a name, as a surface.
QRgb folderIconColor(const QColor& color);

// What the icon of a folder tells.
struct FolderIcon
{
    QList<QRgb> colors{}; // what comes together in it, at most three
    bool isOpen = false;
    bool isHollow = false;
    bool isLink = false;
    bool hasError = false;
    bool isArchive = false;

    QByteArray key() const;
};

FolderIcon folderIcon(const folders::FolderNode& folder, folders::Side side, bool isOpen,
                      const FolderColorScheme& scheme, const folders::ViewSettings& view);

// Draws the icons of folders and of content results, each once.
class FolderIcons
{
public:
    QPixmap pixmap(const FolderIcon& icon, int size, qreal devicePixelRatio);
    // The sign in the center of a line, or nothing.
    static void drawResult(QPainter& painter, const QRectF& area, const folders::FolderNode& node,
                           const FolderColorScheme& scheme);

private:
    QHash<QByteArray, QPixmap> m_pixmaps;
};

} // namespace chrono_compare
