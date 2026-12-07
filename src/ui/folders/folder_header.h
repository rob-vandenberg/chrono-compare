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

#include "folders/folder_columns.h"
#include "folders/folder_tree_view.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// folder_header.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

// The captions of the columns above both trees; what is done to a column is done on both sides.
class FolderHeader : public QWidget
{
    Q_OBJECT

public:
    explicit FolderHeader(FolderTreeView& tree, QWidget* parent = nullptr);

    void setSort(const folders::SortOrder& sort);
    QSize sizeHint() const override;

signals:
    void sortRequested(chrono_compare::folders::Column column, chrono_compare::folders::Side side);
    void columnsChanged(const chrono_compare::FolderColumns& columns);
    void menuRequested(const QPoint& globalPosition);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    struct Hit
    {
        bool onColumn = false;
        bool onBorder = false; // at the left side of the column, where it is made wider or narrower
        folders::Column column = folders::Column::Name;
        folders::Side side = folders::Side::Left;
        int width = 0;
    };
    Hit hitAt(int x) const;

    FolderTreeView& m_tree;
    folders::SortOrder m_sort;
    Hit m_pressed;
    int m_pressedX = 0;
    bool m_hasMoved = false;
};

} // namespace chrono_compare
