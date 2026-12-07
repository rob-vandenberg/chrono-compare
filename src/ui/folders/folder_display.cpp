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

#include "folders/folder_display.h"

#include "home/dropped_urls.h"

#include <QDragEnterEvent>
#include <QMimeData>

// --- Version ------------------------------------------------------------
// folder_display.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Two or three panes
// v0.0.13: Items dragged to the other side
// v0.0.10: Initial release

namespace chrono_compare {

FolderDisplay::FolderDisplay(FolderRowModel& model, FolderSelection& selection, QSettings& settings, QWidget* parent)
    : QWidget(parent)
    , m_tree(new FolderTreeView(model, selection, this))
    , m_header(new FolderHeader(*m_tree, this))
    , m_leftPath(new FolderPathBar(folders::Side::Left, settings, this))
    , m_rightPath(new FolderPathBar(folders::Side::Right, settings, this))
    , m_settings(settings)
{
    setAcceptDrops(true);
    setFocusProxy(m_tree);
}

FolderPathBar& FolderDisplay::pathBar(folders::Side side) const
{
    return side == folders::Side::Center && m_centerPath != nullptr ? *m_centerPath
         : side == folders::Side::Left                              ? *m_leftPath
                                                                    : *m_rightPath;
}

FolderPathBar& FolderDisplay::centerBar()
{
    if (m_centerPath == nullptr) {
        m_centerPath = new FolderPathBar(folders::Side::Center, m_settings, this);
    }
    return *m_centerPath;
}

void FolderDisplay::setPanel(QWidget* panel)
{
    m_panel = panel;
    panel->setParent(this);
    arrange();
}

void FolderDisplay::setBetweenPaths(QWidget* widget)
{
    m_betweenPaths = widget;
    widget->setParent(this);
    arrange();
}

void FolderDisplay::arrange()
{
    const int panelHeight = m_panel == nullptr ? 0 : m_panel->sizeHint().height();
    const int barHeight = m_leftPath->sizeHint().height() + 2;
    const int headerHeight = m_header->sizeHint().height();
    const int top = barHeight + panelHeight;
    m_tree->setGeometry(0, top + headerHeight, width(), std::max(0, height() - top - headerHeight));
    const int right = m_tree->rightPaneStart();
    const bool hasCenter = m_centerPath != nullptr && m_tree->panes().contains(folders::Side::Center);
    const int leftEnd = hasCenter ? m_tree->paneStart(folders::Side::Center) : right;
    m_leftPath->setGeometry(0, 1, m_betweenPaths == nullptr ? leftEnd - 2 : m_tree->paneWidth(), barHeight - 2);
    if (m_centerPath != nullptr) {
        m_centerPath->setVisible(hasCenter);
        m_centerPath->setGeometry(leftEnd, 1, right - leftEnd - 2, barHeight - 2);
    }
    m_rightPath->setGeometry(right, 1, width() - right - 2, barHeight - 2);
    m_header->setGeometry(0, top, width(), headerHeight);
    if (m_panel != nullptr) {
        m_panel->setGeometry(0, barHeight, width(), panelHeight);
    }
    if (m_betweenPaths != nullptr) {
        const QSize size = m_betweenPaths->sizeHint();
        m_betweenPaths->setGeometry(m_tree->paneWidth() + (m_tree->centerWidth() - size.width()) / 2, 1, size.width(),
                                    barHeight - 2);
    }
}

void FolderDisplay::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrange();
}

// The trees know their width only once they are laid out.
void FolderDisplay::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    arrange();
}

void FolderDisplay::dragEnterEvent(QDragEnterEvent* event)
{
    dragMoveEvent(event);
}

// Own items go to the other side, copied, or moved with Shift; folders from elsewhere become base folders.
void FolderDisplay::dragMoveEvent(QDragMoveEvent* event)
{
    if (event->source() == m_tree) {
        const bool onOther = event->mimeData()->data(QLatin1String(itemsFormat)) != sideNameAt(event->position());
        event->setDropAction(event->modifiers() & Qt::ShiftModifier ? Qt::MoveAction : Qt::CopyAction);
        event->setAccepted(onOther);
    } else if (!localPaths(event->mimeData()).isEmpty()) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    } else {
        event->ignore();
    }
}

QByteArray FolderDisplay::sideNameAt(const QPointF& position) const
{
    const int edge = m_tree->centerWidth() / 2;
    if (m_tree->panes().contains(folders::Side::Center) && position.x() >= m_tree->paneStart(folders::Side::Center) - edge
        && position.x() < m_tree->rightPaneStart() - edge) {
        return "center";
    }
    return position.x() < m_tree->rightPaneStart() - edge ? "left" : "right";
}

void FolderDisplay::dropEvent(QDropEvent* event)
{
    const QByteArray name = sideNameAt(event->position());
    const folders::Side side = name == "left"    ? folders::Side::Left
                             : name == "center" ? folders::Side::Center
                                                : folders::Side::Right;
    if (event->source() == m_tree) {
        if (event->mimeData()->data(QLatin1String(itemsFormat)) == sideNameAt(event->position())) {
            return;
        }
        // Copied, whatever becomes of it: the source never takes away what it dragged.
        event->setDropAction(Qt::CopyAction);
        event->accept();
        emit itemsDropped(side, event->modifiers() & Qt::ShiftModifier);
        return;
    }
    const QStringList paths = localPaths(event->mimeData());
    if (paths.isEmpty()) {
        return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
    emit pathsDropped(paths, side);
}

} // namespace chrono_compare
