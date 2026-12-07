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

#include "frame/command_target.h"
#include "frame/session_view.h"

#include <QMainWindow>
#include <QSet>

#include <functional>

// --- Version ------------------------------------------------------------
// main_window.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: A view is cleared; changed sessions are asked about
// v0.0.5: Initial release

class QLabel;
class QStackedWidget;

namespace chrono_compare {

class CommandBars;
class SessionTabBar;
class WindowManager;

// One window with its tabs. The menus, the toolbar, the status bar and the
// title are those of the current tab's view.
class MainWindow : public QMainWindow, public CommandTarget
{
    Q_OBJECT

public:
    explicit MainWindow(WindowManager& manager);
    ~MainWindow() override;

    void addView(SessionView* view);
    void replaceView(SessionView* previous, SessionView* view);
    // Takes the view out without asking; the window closes when it was the last one.
    void takeView(SessionView* view);
    void setCurrentView(SessionView* view);
    void closeView(SessionView* view);
    // Puts an empty session of the same type in the view's place, with the questions of closing it.
    void clearView(SessionView* view);

    SessionView* currentView() const;
    QList<SessionView*> views() const;
    SessionTabBar* tabBar() const { return m_tabBar; }
    CommandBars& commandBars() const { return *m_commandBars; }

    // Asks every view whether it may close; on Later, resume is called once it can be asked again.
    CloseAnswer queryCloseAll(const std::function<void()>& resume);
    void forgetCloseAnswers();
    // The person said yes to closing all of it, so the window does not ask that again.
    void setCloseConfirmed() { m_closeConfirmed = true; }
    void applyTabOptions();

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;
    QWidget* createToolbarWidget(const QString& id, QWidget* parent) override;

    QMenu* createPopupMenu() override { return nullptr; } // the toolbar has its own menu

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void insertView(int index, SessionView* view);
    void removeFromTabs(SessionView* view);
    int indexOf(const SessionView* view) const;
    SessionView* viewAt(int index) const;
    CloseAnswer queryClose(SessionView* view, const std::function<void()>& resume);
    void onCloseDecided(SessionView* view, bool close);
    void showCurrent();
    void updateTitles();
    void updateStatusBar();
    void updateTabBarVisibility();
    void showTabMenu(int index, const QPoint& position);
    bool runWindowCommand(const QString& id, bool checked);
    void fillNewSessionMenu(QMenu& menu);
    void fillSessionsMenu(QMenu& menu, const QString& parentId);

    WindowManager& m_manager;
    SessionTabBar* m_tabBar;
    QStackedWidget* m_stack;
    CommandBars* m_commandBars;
    QList<QLabel*> m_statusLabels;
    QSet<SessionView*> m_clearedViews;   // answered that they may close
    bool m_closeConfirmed = false;
    std::function<void()> m_resumeClose; // after a view that answered Later
};

} // namespace chrono_compare
