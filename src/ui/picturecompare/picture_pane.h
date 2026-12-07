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

#include "picturecompare/picture_colors.h"
#include "picturecompare/picture_levels.h"
#include "picturecompare/picture_viewport.h"

#include <QAbstractScrollArea>
#include <QPointer>

#include <optional>

// --- Version ------------------------------------------------------------
// picture_pane.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

class PictureSession;

// Shows the left picture, the right one, or their difference.
class PicturePane : public QAbstractScrollArea
{
    Q_OBJECT

public:
    enum class Kind { Left, Right, Difference };

    PicturePane(Kind kind, PictureSession& session, PictureViewport& viewport, QWidget* parent = nullptr);

    Kind kind() const { return m_kind; }
    void setColors(const PictureColors& colors);
    // The place both pictures are marked at.
    void setMark(std::optional<QPoint> place);

    QPointF toScreen(QPointF place) const;
    QPointF toPicture(QPointF point) const;

signals:
    void hovered(std::optional<QPoint> place);
    void focused();
    void menuRequested(const QPoint& position);
    void pathsDropped(const QStringList& paths);
    void nudged(const QPoint& by); // by the keys
    void offsetDragged(const QPoint& offset);
    void escaped();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;
    bool viewportEvent(QEvent* event) override;

private:
    enum class Drag { None, Pan, Offset };

    // Pixels of the window for one of a picture.
    double scale() const;
    QPointF origin() const;
    void follow();
    QPixmap checkerboard() const;
    void drawGround(QPainter& painter, const QRectF& target) const;
    void drawPicture(QPainter& painter, const PictureLevels& levels, const QRect& area, bool hasAlpha) const;
    void drawMark(QPainter& painter) const;

    const Kind m_kind;
    PictureSession& m_session;
    PictureViewport& m_viewport;
    PictureColors m_colors;
    std::optional<QPoint> m_mark;
    bool m_following = false;
    Drag m_drag = Drag::None;
    QPointF m_dragStart;
    QPointF m_dragCenter;
    QPoint m_dragOffset;
    double m_dragScale = 1;
};

} // namespace chrono_compare
