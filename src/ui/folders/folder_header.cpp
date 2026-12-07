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

#include "folders/folder_header.h"

#include "settings/program_scale.h"

#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QPainter>

// --- Version ------------------------------------------------------------
// folder_header.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.15: Two or three panes
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int borderReach = 4;
constexpr int narrowestColumn = 24;
constexpr int textMargin = 5;

} // namespace

FolderHeader::FolderHeader(FolderTreeView& tree, QWidget* parent)
    : QWidget(parent)
    , m_tree(tree)
{
    setMouseTracking(true);
}

void FolderHeader::setSort(const SortOrder& sort)
{
    m_sort = sort;
    update();
}

QSize FolderHeader::sizeHint() const
{
    return {scaledSize(200), fontMetrics().height() + scaledSize(8)};
}

FolderHeader::Hit FolderHeader::hitAt(int x) const
{
    const int pane = m_tree.paneWidth();
    Hit hit;
    int start = 0;
    for (const Side side : m_tree.panes()) {
        if (x >= m_tree.paneStart(side)) {
            hit.side = side;
            start = m_tree.paneStart(side);
        }
    }
    x -= start;
    if (x < 0 || x >= pane || (start == 0 && m_tree.paneStart(m_tree.panes().first()) > 0)) {
        return hit;
    }
    for (const FolderColumns::Place& place : m_tree.columns().places(pane, fontMetrics())) {
        const bool nearStart = place.left > 0 && std::abs(x - place.left) < scaledSize(borderReach);
        if (nearStart || (x >= place.left && x < place.left + place.width)) {
            hit.onColumn = true;
            hit.onBorder = nearStart;
            hit.column = place.column;
            hit.width = place.width;
        }
    }
    return hit;
}

void FolderHeader::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::Base));
    const int pane = m_tree.paneWidth();
    const QColor line = palette().color(QPalette::Mid);
    QColor thin = line;
    thin.setAlpha(110);
    for (const Side side : m_tree.panes()) {
        const int start = m_tree.paneStart(side);
        for (const FolderColumns::Place& place : m_tree.columns().places(pane, fontMetrics())) {
            const QRect cell(start + place.left, 0, place.width, height());
            if (place.left > 0) {
                painter.setPen(thin);
                painter.drawLine(cell.left(), 0, cell.left(), height());
            }
            painter.setPen(palette().color(QPalette::Text));
            const QRect text = cell.adjusted(scaledSize(textMargin), scaledSize(4), -scaledSize(textMargin), 0);
            painter.drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
                             fontMetrics().elidedText(folderColumnCaption(place.column), Qt::ElideRight, text.width()));
            if (place.column == m_sort.column) {
                const int x = cell.center().x();
                const int tip = m_sort.descending ? 5 : 1;
                const int foot = m_sort.descending ? 1 : 5;
                painter.setRenderHint(QPainter::Antialiasing);
                painter.setPen(QPen(palette().color(QPalette::Mid).darker(120), 1.2));
                painter.drawPolyline(QPolygonF({QPointF(x - 4, foot), QPointF(x, tip), QPointF(x + 4, foot)}));
                painter.setRenderHint(QPainter::Antialiasing, false);
            }
        }
    }
    painter.setPen(line);
    for (const Side side : m_tree.panes()) {
        const int start = m_tree.paneStart(side);
        if (start > 0) {
            painter.drawLine(start - 1, 0, start - 1, height());
        }
        if (side != m_tree.panes().last()) {
            painter.drawLine(start + pane, 0, start + pane, height());
        }
    }
    painter.drawLine(0, height() - 1, width(), height() - 1);
    painter.drawLine(0, 0, width(), 0);
}

void FolderHeader::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_pressed = hitAt(event->position().toPoint().x());
        m_pressedX = event->position().toPoint().x();
        m_hasMoved = false;
    }
}

void FolderHeader::mouseMoveEvent(QMouseEvent* event)
{
    const int x = event->position().toPoint().x();
    if (!(event->buttons() & Qt::LeftButton)) {
        setCursor(hitAt(x).onBorder ? Qt::SplitHCursor : Qt::ArrowCursor);
        return;
    }
    if (m_pressed.onBorder) {
        m_hasMoved = true;
        FolderColumns columns = m_tree.columns();
        columns.widths.insert(m_pressed.column, std::max(narrowestColumn, qRound((m_pressed.width + m_pressedX - x) * 100.0 / programScale())));
        emit columnsChanged(columns);
    }
}

void FolderHeader::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_pressed.onColumn || m_pressed.onBorder || m_hasMoved) {
        return;
    }
    const Hit hit = hitAt(event->position().toPoint().x());
    if (hit.onColumn && hit.column == m_pressed.column && hit.side == m_pressed.side) {
        emit sortRequested(hit.column, hit.side);
    }
}

void FolderHeader::contextMenuEvent(QContextMenuEvent* event)
{
    emit menuRequested(event->globalPos());
}

} // namespace chrono_compare
