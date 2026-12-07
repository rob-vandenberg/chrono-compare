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

#include "mediacompare/media_colors.h"
#include "mediacompare/media_row_model.h"
#include "mediacompare/media_view_options.h"

#include <QTreeView>

// --- Version ------------------------------------------------------------
// media_tree.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

// The items of one side.
class MediaTree : public QTreeView
{
    Q_OBJECT

public:
    explicit MediaTree(MediaSide side, QWidget* parent = nullptr);

    MediaRowModel& rows() const { return *m_rows; }
    const MediaColors& colors() const { return m_colors; }
    bool showsWhitespace() const { return m_options.visibleWhitespace; }
    void setOptions(const MediaViewOptions& options, const MediaColors& colors);
    // Whether the other side has a file at all: else nothing is missing here.
    void setGapsShown(bool shown) { m_showGaps = shown; }
    // The current item and what is open are those of the other side.
    void linkTo(MediaTree& other);
    // The items shown, one per line, as "name<tab>value".
    QString selectedText() const;
    QList<int> selectedPlaces() const;

signals:
    void focused();
    void menuRequested(const QPoint& globalPosition);
    void pathsDropped(const QStringList& paths);

protected:
    void drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void focusInEvent(QFocusEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void applyFont();
    QModelIndex sameIndex(const QModelIndex& index) const;

    MediaRowModel* m_rows;
    MediaViewOptions m_options;
    MediaColors m_colors;
    bool m_showGaps = false;
};

} // namespace chrono_compare
