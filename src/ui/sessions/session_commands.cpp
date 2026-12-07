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


#include "sessions/session_commands.h"

#include "frame/command_ids.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "sessions/save_session_dialog.h"
#include "sessions/session_settings_dialog.h"

#include <QMessageBox>

// --- Version ------------------------------------------------------------
// session_commands.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

using ViewCommand = std::function<void(SessionView& view)>;
using ViewCondition = std::function<bool(const SessionView& view)>;

void addCommand(WindowManager& windows, const QString& id, const ViewCommand& run, const ViewCondition& isEnabled,
                const ViewCondition& isChecked = {})
{
    windows.setProgramCommand(
        id,
        [run](MainWindow* window) {
            if (SessionView* view = window->currentView()) {
                run(*view);
            }
        },
        [isEnabled, isChecked](MainWindow* window) {
            const SessionView* view = window->currentView();
            return CommandState{.enabled = view != nullptr && isEnabled(*view),
                                .checked = view != nullptr && isChecked && isChecked(*view)};
        });
}

} // namespace

SessionCommands::SessionCommands(WindowManager& windows, QObject* parent)
    : QObject(parent)
    , m_windows(windows)
{
    const ViewCondition always = [](const SessionView&) { return true; };
    addCommand(windows, command_ids::saveSession, [this](SessionView& view) { save(view); },
               [this](const SessionView& view) { return !isSaved(view) || !isLocked(view); });
    addCommand(windows, command_ids::saveSessionAs, [this](SessionView& view) { saveAs(view); }, always);
    addCommand(windows, command_ids::sessionSettings, [this](SessionView& view) { showSettings(view); },
               [](const SessionView& view) { return SessionSettingsDialog::isAvailable(view.type()); });
    addCommand(
        windows, command_ids::sessionLocked,
        [this](SessionView& view) {
            m_windows.sessionStore().setLocked(view.sessionRecord().storeId, !isLocked(view));
        },
        [this](const SessionView& view) { return isSaved(view); },
        [this](const SessionView& view) { return isSaved(view) && isLocked(view); });
    addCommand(
        windows, command_ids::clearSession,
        [this](SessionView& view) {
            if (MainWindow* window = m_windows.windowOf(&view)) {
                window->clearView(&view);
            }
        },
        always);
    windows.setCloseCheck([this](SessionView* view) { return mayClose(*view); });
    connect(&windows.sessionStore(), &SessionStore::changed, this, &SessionCommands::updateNames);
}

bool SessionCommands::isSaved(const SessionView& view) const
{
    const SessionRecord record = view.sessionRecord();
    const SessionNode node = m_windows.sessionStore().node(record.storeId);
    return !record.name.isEmpty() && !node.id.isEmpty() && !node.isFolder
        && !m_windows.sessionStore().isReadOnly(node.id);
}

bool SessionCommands::isLocked(const SessionView& view) const
{
    return m_windows.sessionStore().node(view.sessionRecord().storeId).record.locked;
}

bool SessionCommands::save(SessionView& view)
{
    if (!isSaved(view)) {
        return saveAs(view);
    }
    SessionRecord record = view.sessionRecord();
    record.locked = false;
    if (!m_windows.sessionStore().update(record.storeId, record)) {
        return false;
    }
    view.markUnchanged();
    return true;
}

bool SessionCommands::saveAs(SessionView& view)
{
    const SessionRecord record = view.sessionRecord();
    const QString name = record.name.isEmpty() ? sessionTitle(record) : record.name;
    SaveSessionDialog dialog(m_windows.sessionStore(), name, record.storeId, view.window());
    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }
    saveIn(view, dialog.folderId(), dialog.name(), dialog.existingId());
    return true;
}

void SessionCommands::saveIn(SessionView& view, const QString& folderId, const QString& name,
                             const QString& existingId)
{
    SessionStore& store = m_windows.sessionStore();
    SessionRecord record = view.sessionRecord();
    record.name = name;
    record.locked = false;
    record.lastUsed = {};
    QString id = existingId;
    if (id.isEmpty() || !store.update(id, record)) {
        id = store.addSession(folderId, record);
    }
    view.setSaved(id, name);
    view.markUnchanged();
}

bool SessionCommands::mayClose(SessionView& view)
{
    if (!view.isSessionChanged() || !isSaved(view) || isLocked(view)) {
        return true;
    }
    if (MainWindow* window = m_windows.windowOf(&view)) {
        // The person sees what is asked about.
        window->setCurrentView(&view);
    }
    const auto answer = QMessageBox::question(&view, tr("Save Session"),
                                              tr("The session \"%1\" has changed. Save it?").arg(view.sessionRecord().name),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                              QMessageBox::Save);
    return answer == QMessageBox::Save ? save(view) : answer == QMessageBox::Discard;
}

void SessionCommands::showSettings(SessionView& view)
{
    auto* dialog = new SessionSettingsDialog(view, view.window());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

// A session renamed in the Home view carries its new name wherever it is open.
void SessionCommands::updateNames()
{
    const QList<MainWindow*> windows = m_windows.windows();
    for (const MainWindow* window : windows) {
        for (SessionView* view : window->views()) {
            const SessionRecord record = view->sessionRecord();
            const SessionNode node = m_windows.sessionStore().node(record.storeId);
            if (record.name.isEmpty() || node.id.isEmpty()) {
                continue;
            }
            if (node.record.name != record.name) {
                view->setSaved(record.storeId, node.record.name);
            } else {
                // Locked or not may have changed.
                emit view->commandsChanged();
            }
        }
    }
}

} // namespace chrono_compare
