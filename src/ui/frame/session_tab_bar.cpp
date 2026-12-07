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

#include "frame/session_tab_bar.h"

#include "frame/main_window.h"
#include "settings/program_scale.h"

#include <QContextMenuEvent>
#include <QDrag>
#include <QMimeData>
#include <QMouseEvent>

// --- Version ------------------------------------------------------------
// session_tab_bar.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

// How far above or below the bar the pointer goes before the tab leaves it.
constexpr int leaveDistance = 12;

} // namespace

SessionTabBar::SessionTabBar(QWidget* parent)
    : QTabBar(parent)
{
    setMovable(true);
    setTabsClosable(true);
    setDocumentMode(true);
    setExpanding(false);
    setElideMode(Qt::ElideMiddle);
    setUsesScrollButtons(true);
    // Qt gives the close buttons their size once, and the tabs their width by it.
    connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, this, [this] {
        QMetaObject::invokeMethod(this, [this] {
            for (int index = 0; index < count(); ++index) {
                for (const ButtonPosition side : {LeftSide, RightSide}) {
                    if (QWidget* button = tabButton(index, side)) {
                        button->resize(button->sizeHint());
                    }
                }
            }
            setIconSize({}); // lays the tabs out anew
        }, Qt::QueuedConnection);
    });
}

void SessionTabBar::setDropTarget(MainWindow* window)
{
    m_dropTarget = window;
}

void SessionTabBar::mousePressEvent(QMouseEvent* event)
{
    m_pressedIndex = event->button() == Qt::LeftButton ? tabAt(event->position().toPoint()) : -1;
    QTabBar::mousePressEvent(event);
}

void SessionTabBar::mouseMoveEvent(QMouseEvent* event)
{
    const int y = event->position().toPoint().y();
    const bool outside = y < -scaledSize(leaveDistance) || y > height() + scaledSize(leaveDistance);
    if (m_pressedIndex >= 0 && event->buttons().testFlag(Qt::LeftButton) && outside) {
        dragOut(event);
        return;
    }
    QTabBar::mouseMoveEvent(event);
}

void SessionTabBar::dragOut(QMouseEvent* event)
{
    // The bar's own move of the tab ends where it is.
    const int index = currentIndex();
    m_pressedIndex = -1;
    QMouseEvent release(QEvent::MouseButtonRelease, event->position(), event->globalPosition(), Qt::LeftButton,
                        Qt::NoButton, event->modifiers());
    QTabBar::mouseReleaseEvent(&release);

    auto* mimeData = new QMimeData;
    mimeData->setData(QStringLiteral("application/x-chrono-compare-tab"), QByteArray());
    auto* drag = new QDrag(this);
    drag->setMimeData(mimeData);
    drag->setPixmap(grab(tabRect(index)));
    m_dropTarget = nullptr;
    drag->exec(Qt::MoveAction);
    if (m_dropTarget != nullptr) {
        emit tabDroppedOn(index, m_dropTarget);
    }
}

void SessionTabBar::mouseReleaseEvent(QMouseEvent* event)
{
    m_pressedIndex = -1;
    if (event->button() == Qt::MiddleButton) {
        if (const int index = tabAt(event->position().toPoint()); index >= 0) {
            emit tabCloseRequested(index);
            return;
        }
    }
    QTabBar::mouseReleaseEvent(event);
}

void SessionTabBar::contextMenuEvent(QContextMenuEvent* event)
{
    if (const int index = tabAt(event->pos()); index >= 0) {
        emit contextMenuRequested(index, event->globalPos());
    }
}

} // namespace chrono_compare
