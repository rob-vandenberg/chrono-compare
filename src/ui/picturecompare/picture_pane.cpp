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

#include "picturecompare/picture_pane.h"

#include "picturecompare/picture_session.h"
#include "settings/program_scale.h"

#include <QContextMenuEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QScrollBar>
#include <QUrl>

#include <algorithm>
#include <cmath>

// --- Version ------------------------------------------------------------
// picture_pane.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr int squareSize = 8;
constexpr int markSize = 6;
constexpr int farNudge = 10;

QStringList localPaths(const QMimeData* data)
{
    QStringList paths;
    const QList<QUrl> urls = data->urls();
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) {
            paths.append(url.toLocalFile());
        }
    }
    return paths;
}

} // namespace

PicturePane::PicturePane(Kind kind, PictureSession& session, PictureViewport& viewport, QWidget* parent)
    : QAbstractScrollArea(parent)
    , m_kind(kind)
    , m_session(session)
    , m_viewport(viewport)
{
    setFrameShape(QFrame::StyledPanel);
    setFocusPolicy(Qt::StrongFocus);
    this->viewport()->setMouseTracking(true);
    this->viewport()->setAttribute(Qt::WA_OpaquePaintEvent);
    setAcceptDrops(kind != Kind::Difference);
    setCursor(kind == Kind::Difference ? Qt::SizeAllCursor : Qt::CrossCursor);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(&viewport, &PictureViewport::changed, this, &PicturePane::follow);
    connect(&session, &PictureSession::picturesChanged, this->viewport(), qOverload<>(&QWidget::update));
    connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, this->viewport(),
            qOverload<>(&QWidget::update));
}

void PicturePane::setColors(const PictureColors& colors)
{
    m_colors = colors;
    viewport()->update();
}

void PicturePane::setMark(std::optional<QPoint> place)
{
    if (m_mark != place) {
        m_mark = place;
        viewport()->update();
    }
}

double PicturePane::scale() const
{
    return m_viewport.zoom() / devicePixelRatioF();
}

// Where the canvas begins. What is smaller than the pane lies in its middle.
QPointF PicturePane::origin() const
{
    const auto place = [](double room, double content, double center) {
        return std::round(content <= room ? (room - content) / 2 : std::clamp(room / 2 - center, room - content, 0.0));
    };
    const QSizeF content = QSizeF(m_viewport.canvas().size()) * scale();
    const QPointF center = (m_viewport.center() - QPointF(m_viewport.canvas().topLeft())) * scale();
    return {place(viewport()->width(), content.width(), center.x()),
            place(viewport()->height(), content.height(), center.y())};
}

QPointF PicturePane::toScreen(QPointF place) const
{
    return origin() + (place - QPointF(m_viewport.canvas().topLeft())) * scale();
}

QPointF PicturePane::toPicture(QPointF point) const
{
    return QPointF(m_viewport.canvas().topLeft()) + (point - origin()) / scale();
}

// Takes over what the panes show together.
void PicturePane::follow()
{
    m_following = true;
    const Qt::ScrollBarPolicy policy = m_viewport.isFitting() ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded;
    setHorizontalScrollBarPolicy(policy);
    setVerticalScrollBarPolicy(policy);
    const QSizeF content = QSizeF(m_viewport.canvas().size()) * scale();
    const QPointF first = origin();
    const auto show = [](QScrollBar* bar, double room, double whole, double start) {
        bar->setPageStep(int(room));
        bar->setSingleStep(std::max(1, int(room / 20)));
        bar->setRange(0, std::max(0, int(std::ceil(whole - room))));
        bar->setValue(int(-start));
    };
    // A bar that appears takes room from the other one, and from the picture: measured until that has settled.
    QSize measured;
    for (int pass = 0; pass < 3 && measured != viewport()->size(); ++pass) {
        measured = viewport()->size();
        show(horizontalScrollBar(), measured.width(), content.width(), std::min(0.0, first.x()));
        show(verticalScrollBar(), measured.height(), content.height(), std::min(0.0, first.y()));
    }
    m_following = false;
    viewport()->update();
}

void PicturePane::scrollContentsBy(int, int)
{
    if (m_following) {
        return;
    }
    const auto center = [](const QScrollBar* bar, double room, double own) {
        return bar->maximum() > 0 ? bar->value() + room / 2 : own;
    };
    const QPointF own = (m_viewport.center() - QPointF(m_viewport.canvas().topLeft())) * scale();
    const QPointF place(center(horizontalScrollBar(), viewport()->width(), own.x()),
                        center(verticalScrollBar(), viewport()->height(), own.y()));
    m_viewport.setCenter(QPointF(m_viewport.canvas().topLeft()) + place / scale());
}

void PicturePane::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    // Without scroll bars, so that what fits does not depend on them.
    m_viewport.setRoom(this, (QSizeF(contentsRect().size()) * devicePixelRatioF()).toSize());
    if (!m_following) {
        follow();
    }
}

// Painting ------------------------------------------------------------------

QPixmap PicturePane::checkerboard() const
{
    const int square = scaledSize(squareSize);
    QPixmap tile(2 * square, 2 * square);
    tile.fill(QColor(0xffffff));
    QPainter painter(&tile);
    painter.fillRect(0, 0, square, square, QColor(0xcccccc));
    painter.fillRect(square, square, square, square, QColor(0xcccccc));
    return tile;
}

void PicturePane::drawGround(QPainter& painter, const QRectF& target) const
{
    if (m_colors.checkerboard) {
        painter.drawTiledPixmap(target, checkerboard(), QPointF());
    } else {
        painter.fillRect(target, m_colors.background);
    }
}

void PicturePane::drawPicture(QPainter& painter, const PictureLevels& levels, const QRect& area, bool hasAlpha) const
{
    if (levels.isEmpty() || area.isEmpty()) {
        return;
    }
    const QRectF target(toScreen(area.topLeft()), QSizeF(area.size()) * scale());
    const QRectF seen = target.intersected(QRectF(viewport()->rect()));
    if (seen.isEmpty()) {
        return;
    }
    if (hasAlpha) {
        drawGround(painter, seen);
    }
    size_t level = 0;
    double pixel = m_viewport.zoom(); // of the screen, for one of the level
    while (level + 1 < levels.images.size() && pixel * 2 <= 1) {
        pixel *= 2;
        ++level;
    }
    const QImage& image = levels.images[level];
    // Only what is seen: at a large zoom the whole would be far too much.
    const double size = scale() * double(1 << level);
    const QPoint first(int((seen.left() - target.left()) / size), int((seen.top() - target.top()) / size));
    const QPoint last(std::min(image.width(), int(std::ceil((seen.right() - target.left()) / size)) + 1),
                      std::min(image.height(), int(std::ceil((seen.bottom() - target.top()) / size)) + 1));
    const QRect part(first, QSize(last.x() - first.x(), last.y() - first.y()));
    painter.save();
    painter.setClipRect(target);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, pixel < 1);
    painter.drawImage(QRectF(target.topLeft() + QPointF(part.topLeft()) * size, QSizeF(part.size()) * size), image,
                      QRectF(part));
    painter.restore();
}

void PicturePane::drawMark(QPainter& painter) const
{
    if (!m_mark || m_kind == Kind::Difference) {
        return;
    }
    const QPointF middle = toScreen(QPointF(*m_mark) + QPointF(0.5, 0.5));
    const double length = scaledSize(markSize);
    // Light in dark, so that it is seen on every picture.
    for (const auto& [color, width] : {std::pair(QColor(Qt::black), 3), std::pair(QColor(Qt::white), 1)}) {
        painter.setPen(QPen(color, width));
        painter.drawLine(middle - QPointF(length, 0), middle + QPointF(length, 0));
        painter.drawLine(middle - QPointF(0, length), middle + QPointF(0, length));
    }
}

void PicturePane::paintEvent(QPaintEvent* event)
{
    QPainter painter(viewport());
    painter.fillRect(event->rect(), m_colors.background);
    const bool leftAlpha = m_session.file(PictureSide::Left).hasAlpha;
    const bool rightAlpha = m_session.file(PictureSide::Right).hasAlpha;
    QRect own;
    if (m_kind != Kind::Right) {
        drawPicture(painter, m_session.levels(PictureSide::Left), m_session.area(PictureSide::Left), leftAlpha);
        own = m_session.area(PictureSide::Left);
    }
    if (m_kind != Kind::Left) {
        drawPicture(painter, m_session.levels(PictureSide::Right), m_session.area(PictureSide::Right), rightAlpha);
        own = m_session.area(PictureSide::Right);
    }
    if (m_kind == Kind::Difference) {
        const bool isBlend = m_session.settings().mode == PictureMode::Blend;
        drawPicture(painter, m_session.differenceLevels(), m_session.difference().overlap,
                    isBlend && (leftAlpha || rightAlpha));
        own = m_session.canvas();
    }
    if (hasFocus() && !own.isEmpty()) {
        const QRectF frame(toScreen(own.topLeft()), QSizeF(own.size()) * scale());
        painter.setPen(m_colors.background.lightness() < 128 ? Qt::white : Qt::black);
        painter.drawRect(frame.adjusted(0, 0, -1, -1));
    }
    drawMark(painter);
}

// Input ---------------------------------------------------------------------

void PicturePane::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton && event->button() != Qt::MiddleButton) {
        return;
    }
    const bool shifts = m_kind == Kind::Difference && event->button() == Qt::LeftButton;
    m_drag = shifts ? Drag::Offset : Drag::Pan;
    m_dragStart = event->position();
    m_dragCenter = m_viewport.center();
    m_dragOffset = m_session.offset();
    m_dragScale = scale();
}

void PicturePane::mouseMoveEvent(QMouseEvent* event)
{
    const QPointF moved = (event->position() - m_dragStart) / m_dragScale;
    if (m_drag == Drag::Pan && !m_viewport.isFitting()) {
        m_viewport.setCenter(m_dragCenter - moved);
    } else if (m_drag == Drag::Offset) {
        emit offsetDragged(m_dragOffset + moved.toPoint());
    }
    const QPointF place = toPicture(event->position());
    const QPoint pixel(int(std::floor(place.x())), int(std::floor(place.y())));
    emit hovered(m_viewport.canvas().contains(pixel) ? std::optional(pixel) : std::nullopt);
}

void PicturePane::mouseReleaseEvent(QMouseEvent*)
{
    m_drag = Drag::None;
}

bool PicturePane::viewportEvent(QEvent* event)
{
    if (event->type() == QEvent::Leave) {
        emit hovered(std::nullopt);
    }
    return QAbstractScrollArea::viewportEvent(event);
}

void PicturePane::wheelEvent(QWheelEvent* event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        const int turned = event->angleDelta().y();
        if (turned != 0) {
            m_viewport.setZoom(m_viewport.zoom() * std::pow(1.25, turned / double(QWheelEvent::DefaultDeltasPerStep)),
                               toPicture(event->position()));
        }
        event->accept();
        return;
    }
    QAbstractScrollArea::wheelEvent(event);
}

void PicturePane::keyPressEvent(QKeyEvent* event)
{
    const int step = event->modifiers() & Qt::ControlModifier ? farNudge : 1;
    const QPoint by = event->key() == Qt::Key_Left ? QPoint(-step, 0)
        : event->key() == Qt::Key_Right            ? QPoint(step, 0)
        : event->key() == Qt::Key_Up               ? QPoint(0, -step)
        : event->key() == Qt::Key_Down             ? QPoint(0, step)
                                                   : QPoint();
    if (m_kind == Kind::Difference && !by.isNull()) {
        emit nudged(by);
    } else if (event->key() == Qt::Key_Escape) {
        event->ignore();
        emit escaped();
    } else {
        QAbstractScrollArea::keyPressEvent(event);
    }
}

void PicturePane::contextMenuEvent(QContextMenuEvent* event)
{
    emit menuRequested(event->globalPos());
}

void PicturePane::dragEnterEvent(QDragEnterEvent* event)
{
    if (!localPaths(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
    }
}

void PicturePane::dragMoveEvent(QDragMoveEvent* event)
{
    event->acceptProposedAction();
}

void PicturePane::dropEvent(QDropEvent* event)
{
    event->acceptProposedAction();
    emit pathsDropped(localPaths(event->mimeData()));
}

void PicturePane::focusInEvent(QFocusEvent* event)
{
    QAbstractScrollArea::focusInEvent(event);
    viewport()->update();
    emit focused();
}

void PicturePane::focusOutEvent(QFocusEvent* event)
{
    QAbstractScrollArea::focusOutEvent(event);
    viewport()->update();
}

} // namespace chrono_compare
