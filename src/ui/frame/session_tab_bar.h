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

#include <QPointer>
#include <QTabBar>

// --- Version ------------------------------------------------------------
// session_tab_bar.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

class MainWindow;

// The tabs of a window. A tab is moved within the bar, or dragged out of it
// onto another window.
class SessionTabBar : public QTabBar
{
    Q_OBJECT

public:
    explicit SessionTabBar(QWidget* parent = nullptr);

    // Called by the window a tab is dropped on. The move itself waits until the drag has ended, because it can
    // close this bar's own window.
    void setDropTarget(MainWindow* window);

signals:
    void tabDroppedOn(int index, chrono_compare::MainWindow* window);
    void contextMenuRequested(int index, const QPoint& globalPosition);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void dragOut(QMouseEvent* event);

    int m_pressedIndex = -1;
    QPointer<MainWindow> m_dropTarget;
};

} // namespace chrono_compare
