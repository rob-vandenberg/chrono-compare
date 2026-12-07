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


#include "sessions/workspace_commands.h"

#include "frame/command_ids.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "sessions/save_workspace_dialog.h"
#include "sessions/startup_options.h"
#include "sessions/workspace_manager_dialog.h"
#include "sessions/workspace_store.h"
#include "settings/shortcut_edit.h"

#include <QAction>
#include <QMenu>

// --- Version ------------------------------------------------------------
// workspace_commands.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const char* const workspaceProperty = "workspace-shortcut";

} // namespace

WorkspaceCommands::WorkspaceCommands(WindowManager& windows, WorkspaceStore& store, QObject* parent)
    : QObject(parent)
    , m_windows(windows)
    , m_store(store)
{
    windows.setProgramMenu(command_ids::loadWorkspace, [this](MainWindow*, QMenu& menu) {
        for (const QString& name : m_store.names()) {
            QString text = name;
            text.replace(QLatin1Char('&'), QLatin1String("&&"));
            if (const QString shortcut = m_store.workspace(name).shortcut; !shortcut.isEmpty()) {
                text += QLatin1Char('\t') + shortcutText(shortcut);
            }
            // Queued, because it closes the window the menu belongs to.
            connect(menu.addAction(text), &QAction::triggered, this, [this, name] { load(name); },
                    Qt::QueuedConnection);
        }
    });
    windows.setProgramCommand(command_ids::manageWorkspaces, [this](MainWindow* window) { manage(window); });
    windows.setProgramCommand(command_ids::saveWorkspaceAs, [this](MainWindow* window) { askSave(window); });
    connect(&windows, &WindowManager::windowCreated, this, &WorkspaceCommands::updateShortcuts);
    connect(&windows, &WindowManager::exiting, this, &WorkspaceCommands::saveAtExit);
    connect(&store, &WorkspaceStore::changed, this, [this] {
        const QList<MainWindow*> all = m_windows.windows();
        for (MainWindow* window : all) {
            updateShortcuts(window);
        }
    });
}

void WorkspaceCommands::save(const QString& name)
{
    Workspace workspace{.name = name};
    const QList<MainWindow*> windows = m_windows.windows();
    for (const MainWindow* window : windows) {
        WorkspaceWindow saved{.geometry = window->saveGeometry()};
        const QList<SessionView*> views = window->views();
        for (const SessionView* view : views) {
            saved.tabs.append(view->sessionRecord());
        }
        saved.currentTab = static_cast<int>(views.indexOf(window->currentView()));
        workspace.windows.append(saved);
    }
    m_store.save(workspace);
}

bool WorkspaceCommands::open(const QString& name)
{
    const Workspace workspace = m_store.workspace(name);
    for (const WorkspaceWindow& window : workspace.windows) {
        m_windows.openWindow(window.tabs, window.currentTab, window.geometry);
    }
    return !workspace.windows.isEmpty();
}

void WorkspaceCommands::load(const QString& name)
{
    if (!m_store.workspace(name).windows.isEmpty()) {
        m_windows.replaceWindows([this, name] { open(name); });
    }
}

void WorkspaceCommands::askSave(MainWindow* window)
{
    auto* dialog = new SaveWorkspaceDialog(m_store, window);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] { save(dialog->name()); });
    dialog->open();
}

void WorkspaceCommands::manage(MainWindow* window)
{
    auto* dialog = new WorkspaceManagerDialog(m_store, m_windows.settings(), m_windows.commandSettings(), window);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

void WorkspaceCommands::saveAtExit()
{
    if (const QString name = StartupOptions::load(m_windows.settings()).saveWorkspaceOnExit; !name.isEmpty()) {
        save(name);
    }
}

void WorkspaceCommands::updateShortcuts(MainWindow* window)
{
    const QList<QAction*> actions = window->actions();
    for (QAction* action : actions) {
        if (action->property(workspaceProperty).toBool()) {
            window->removeAction(action);
            action->deleteLater();
        }
    }
    for (const QString& name : m_store.names()) {
        const QString shortcut = m_store.workspace(name).shortcut;
        if (shortcut.isEmpty()) {
            continue;
        }
        auto* action = new QAction(name, window);
        action->setProperty(workspaceProperty, true);
        action->setShortcut(QKeySequence::fromString(shortcut, QKeySequence::PortableText));
        connect(action, &QAction::triggered, this, [this, name] { load(name); }, Qt::QueuedConnection);
        window->addAction(action);
    }
}

} // namespace chrono_compare
