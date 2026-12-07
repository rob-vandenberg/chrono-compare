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

#include "frame/main_window.h"

#include "frame/command_bars.h"
#include "frame/command_icon.h"
#include "frame/command_ids.h"
#include "frame/session_store.h"
#include "frame/session_tab_bar.h"
#include "frame/session_view_registry.h"
#include "frame/window_manager.h"

#include <QAction>
#include <QMenu>

// --- Version ------------------------------------------------------------
// main_window_commands.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Program menus and shared sessions
// v0.0.5: Initial release

// The commands a window carries out itself, whatever its current view is.
namespace chrono_compare {

namespace {

void addSession(QMenu& menu, const QString& text, SessionType type, const std::function<void()>& open)
{
    QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), text);
    action->setEnabled(SessionViewRegistry::instance().isAvailable(type));
    QObject::connect(action, &QAction::triggered, &menu, open);
}

// Menu text in which an & of a name is shown, not used as a mark.
QString menuName(QString name)
{
    return name.replace(QLatin1Char('&'), QLatin1String("&&"));
}

} // namespace

std::optional<CommandState> MainWindow::commandState(const QString& id) const
{
    const SessionView* view = currentView();
    if (view == nullptr) {
        return std::nullopt;
    }
    if (const std::optional<CommandState> state = view->commandState(id)) {
        return state;
    }
    if (id == command_ids::newSession || id == command_ids::newTab || id == command_ids::newWindow
        || id == command_ids::openSession || id == command_ids::closeTab || id == command_ids::exit
        || id == command_ids::home) {
        return CommandState{};
    }
    if (id == command_ids::nextTab || id == command_ids::previousTab) {
        return CommandState{.enabled = m_tabBar->count() > 1};
    }
    if (id == command_ids::toolbar) {
        return CommandState{.checked = m_manager.commandSettings().isToolbarVisible(view->type())};
    }
    if (id == command_ids::editTextFile) {
        return CommandState{.enabled = SessionViewRegistry::instance().isAvailable(SessionType::TextEdit)};
    }
    if (id == command_ids::viewPatch) {
        return CommandState{.enabled = SessionViewRegistry::instance().isAvailable(SessionType::TextPatch)};
    }
    return m_manager.programCommandState(id, const_cast<MainWindow*>(this));
}

bool MainWindow::runCommand(const QString& id, bool checked)
{
    SessionView* view = currentView();
    return (view != nullptr && view->runCommand(id, checked)) || runWindowCommand(id, checked);
}

bool MainWindow::runWindowCommand(const QString& id, bool checked)
{
    const auto openNew = [this](SessionType type) {
        m_manager.openSession(m_manager.sessionStore().defaults(type), SessionOrigin::New, currentView());
    };
    if (id == command_ids::newTab) {
        m_manager.openHome(this);
    } else if (id == command_ids::newWindow) {
        m_manager.openWindow();
    } else if (id == command_ids::openSession) {
        openNew(SessionType::Home);
    } else if (id == command_ids::home) {
        for (SessionView* view : views()) {
            if (view->type() == SessionType::Home) {
                setCurrentView(view);
                return true;
            }
        }
        m_manager.openHome(this);
    } else if (id == command_ids::closeTab) {
        closeView(currentView());
    } else if (id == command_ids::exit) {
        m_manager.exit();
    } else if (id == command_ids::nextTab || id == command_ids::previousTab) {
        const int step = id == command_ids::nextTab ? 1 : m_tabBar->count() - 1;
        m_tabBar->setCurrentIndex((m_tabBar->currentIndex() + step) % m_tabBar->count());
    } else if (id == command_ids::toolbar) {
        m_manager.commandSettings().setToolbarVisible(currentView()->type(), checked);
    } else if (id == command_ids::editTextFile) {
        openNew(SessionType::TextEdit);
    } else if (id == command_ids::viewPatch) {
        openNew(SessionType::TextPatch);
    } else {
        return m_manager.runProgramCommand(id, this);
    }
    return true;
}

void MainWindow::fillNewSessionMenu(QMenu& menu)
{
    for (const SessionType type : newSessionTypes()) {
        addSession(menu, sessionTypeCaption(type), type, [this, type] {
            m_manager.openSession(m_manager.sessionStore().defaults(type), SessionOrigin::New, currentView());
        });
    }
}

void MainWindow::fillSessionsMenu(QMenu& menu, const QString& parentId)
{
    for (const SessionNode& node : m_manager.sessionStore().children(parentId)) {
        if (node.isFolder) {
            fillSessionsMenu(*menu.addMenu(artIcon(QStringLiteral("session-group")), menuName(node.name)), node.id);
        } else {
            addSession(menu, menuName(sessionTitle(node.record)), node.record.type, [this, record = node.record] {
                m_manager.openSession(record, SessionOrigin::New, currentView());
            });
        }
    }
}

void MainWindow::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id == command_ids::newSession) {
        fillNewSessionMenu(menu);
    } else if (id == command_ids::openSession) {
        fillNewSessionMenu(*menu.addMenu(artIcon(QStringLiteral("session-group")), tr("New")));
        if (!m_manager.sessionStore().children(SessionStore::autoSavedRoot()).isEmpty()) {
            QMenu* autoSaved = menu.addMenu(artIcon(QStringLiteral("session-group")), tr("Auto-saved"));
            fillSessionsMenu(*autoSaved, SessionStore::autoSavedRoot());
        }
        fillSessionsMenu(menu, SessionStore::savedRoot());
        if (!m_manager.sessionStore().children(SessionStore::sharedRoot()).isEmpty()) {
            QMenu* shared = menu.addMenu(artIcon(QStringLiteral("session-group")), tr("Shared"));
            fillSessionsMenu(*shared, SessionStore::sharedRoot());
        }
    } else if (SessionView* view = currentView()) {
        if (!m_manager.fillProgramMenu(id, this, menu)) {
            view->fillCommandMenu(id, menu);
        }
    }
}

QWidget* MainWindow::createToolbarWidget(const QString& id, QWidget* parent)
{
    SessionView* view = currentView();
    return view == nullptr ? nullptr : view->createToolbarWidget(id, parent);
}

} // namespace chrono_compare
