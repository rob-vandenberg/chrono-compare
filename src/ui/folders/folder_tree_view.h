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
#include "folders/folder_icons.h"
#include "folders/folder_selection.h"

#include <QAbstractScrollArea>
#include <QElapsedTimer>

#include <functional>

// --- Version ------------------------------------------------------------
// folder_tree_view.h 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.15: Two or three panes
// v0.0.13: Lines named by hashes
// v0.0.10: Initial release

namespace chrono_compare {

// The two trees of a folder view next to each other, with the center between them: one list of lines, one scroll
// bar, one keyboard.
class FolderTreeView : public QAbstractScrollArea
{
    Q_OBJECT

public:
    FolderTreeView(FolderRowModel& model, FolderSelection& selection, QWidget* parent = nullptr);

    void setScheme(const FolderColorScheme& scheme);
    void setColumns(const FolderColumns& columns);
    const FolderColumns& columns() const { return m_columns; }

    // The panes; the center lies between them.
    int paneWidth() const;
    int centerWidth() const;
    // What is drawn between the panes; without it, the result.
    using DrawCenter = std::function<void(QPainter& painter, const QRect& area, const FolderRow& row)>;
    void setCenter(int width, DrawCenter draw);
    // The sides that are shown, from left to right. With an action column, what is drawn in the center of two panes is
    // drawn in front of them all.
    void setPanes(const QList<folders::Side>& panes, bool actionColumn);
    const QList<folders::Side>& panes() const { return m_panes; }
    int paneStart(folders::Side side) const;
    int rightPaneStart() const { return paneStart(folders::Side::Right); }
    SideMark sidesAt(int x) const;

    void scrollToRow(int row);

    // The next click picks an item and selects nothing; Escape ends it.
    void startPicking();
    void stopPicking();
    bool isPicking() const { return m_isPicking; }

signals:
    void activated(const chrono_compare::folders::FolderNode* node, chrono_compare::SideMark sides);
    void picked(const chrono_compare::folders::FolderNode* node, chrono_compare::SideMark sides);
    void menuRequested(const QPoint& globalPosition);
    void deleteRequested();
    void upRequested();
    // The selection of a side is dragged away.
    void dragRequested(chrono_compare::folders::Side from);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    bool viewportEvent(QEvent* event) override;

private:
    int rowHeight() const;
    int rowAt(int y) const;
    int rowsPerPage() const;
    void updateScrollBar();
    void onModelChanged();
    void drawSide(QPainter& painter, const FolderRow& row, const QRect& area, folders::Side side);
    void drawTreeLines(QPainter& painter, const FolderRow& row, const QRect& cell, folders::Side side);
    void askCrc(const folders::FolderNode& node, folders::Side side);
    void drawMessage(QPainter& painter);
    QColor rowTint(const folders::FolderNode& node) const;
    void moveTo(int row, bool extend, bool keepSelection);
    void searchName(const QString& text);
    bool handleKey(QKeyEvent* event);
    void openOrClose(bool open);

    FolderRowModel& m_model;
    FolderSelection& m_selection;
    FolderColorScheme m_scheme;
    FolderColumns m_columns;
    FolderIcons m_icons;
    FolderRowKey m_topKey;  // the line at the top, so that it stays there when lines come above it
    QSet<QByteArray> m_crcAsked;
    int m_anchor = -1;
    SideMark m_anchorSides;
    QList<folders::Side> m_panes{folders::Side::Left, folders::Side::Right};
    bool m_hasActionColumn = false;
    int m_centerWidth = 33;
    DrawCenter m_drawCenter;
    bool m_isSwiping = false;
    bool m_mayDrag = false;
    QPoint m_pressed;
    SideMark m_pressedSides;
    int m_pressedRow = -1;
    bool m_isPicking = false;
    QString m_typed;
    QElapsedTimer m_typedAt;
};

} // namespace chrono_compare
