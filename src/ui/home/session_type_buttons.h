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

#include "frame/session_type.h"

#include <QHash>
#include <QToolButton>
#include <QWidget>

// --- Version ------------------------------------------------------------
// session_type_buttons.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

class QGridLayout;
class QLabel;
class QSettings;

namespace chrono_compare {

// One large button; files and folders can be dropped on it.
class SessionTypeButton : public QToolButton
{
    Q_OBJECT

public:
    explicit SessionTypeButton(SessionType type, QWidget* parent = nullptr);
    SessionType type() const { return m_type; }

signals:
    void pathsDropped(chrono_compare::SessionType type, const QStringList& paths);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    const SessionType m_type;
    QPoint m_pressedAt;
};

// The arrow to the other page; a session icon dropped on it moves there.
class SessionPageArrow : public QToolButton
{
    Q_OBJECT

public:
    explicit SessionPageArrow(const QString& iconName, QWidget* parent = nullptr);

signals:
    void typeDropped(chrono_compare::SessionType type);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
};

// The large buttons of the Home view, on two pages the person arranges.
class SessionTypeButtons : public QWidget
{
    Q_OBJECT

public:
    explicit SessionTypeButtons(QSettings& settings, QWidget* parent = nullptr);

    SessionTypeButton* button(SessionType type) const { return m_buttons.value(type); }

signals:
    void startRequested(chrono_compare::SessionType type);
    void pathsDropped(chrono_compare::SessionType type, const QStringList& paths);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void showPage(int page);
    void arrange();
    void moveToPage(SessionType type, int page);
    QList<SessionType> typesOf(int page) const;

    QSettings& m_settings;
    QHash<SessionType, SessionTypeButton*> m_buttons;
    QWidget* m_area;
    QGridLayout* m_grid;
    QLabel* m_hint;
    SessionPageArrow* m_previous;
    SessionPageArrow* m_next;
    int m_page = 0;
};

} // namespace chrono_compare
