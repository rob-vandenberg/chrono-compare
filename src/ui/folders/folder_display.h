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

#include "folders/folder_header.h"
#include "folders/folder_path_bar.h"
#include "folders/folder_tree_view.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// folder_display.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Two or three panes
// v0.0.13: Items dragged to the other side
// v0.0.10: Initial release

namespace chrono_compare {

// The path bars, the column captions and the two trees. Takes folders dropped on a side.
class FolderDisplay : public QWidget
{
    Q_OBJECT

public:
    // Marks what is dragged from a tree; its content is "left" or "right".
    static constexpr const char* itemsFormat = "application/x-chrono-compare-folder-items";

    FolderDisplay(FolderRowModel& model, FolderSelection& selection, QSettings& settings, QWidget* parent = nullptr);

    FolderTreeView& tree() const { return *m_tree; }
    FolderHeader& header() const { return *m_header; }
    FolderPathBar& pathBar(folders::Side side) const;
    // The path bar of the center; made when it is first asked for.
    FolderPathBar& centerBar();
    // After the panes of the trees changed.
    void panesChanged() { arrange(); m_header->update(); }
    // Between the path bars and the trees.
    void setPanel(QWidget* panel);
    // Between the two path bars.
    void setBetweenPaths(QWidget* widget);

signals:
    void pathsDropped(const QStringList& paths, chrono_compare::folders::Side side);
    // The items that are dragged from one tree were dropped on that side.
    void itemsDropped(chrono_compare::folders::Side target, bool move);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void arrange();
    QByteArray sideNameAt(const QPointF& position) const;

    FolderTreeView* m_tree;
    FolderHeader* m_header;
    FolderPathBar* m_leftPath;
    FolderPathBar* m_rightPath;
    FolderPathBar* m_centerPath = nullptr;
    QSettings& m_settings;
    QWidget* m_panel = nullptr;
    QWidget* m_betweenPaths = nullptr;
};

} // namespace chrono_compare
