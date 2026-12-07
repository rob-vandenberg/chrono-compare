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


#include "sessions/program.h"

#include "places/place_services.h"
#include "places/places.h"
#include "remote/remote_address.h"
#include "remote/remote_places.h"
#include "remote/remote_services.h"

#include "hex/hex_formats.h"

#include "formats/file_format_library.h"
#include "help/help_commands.h"
#include "update/update_offers.h"
#include "update/updater.h"
#include "frame/command_ids.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "sessions/file_session_store.h"
#include "sessions/session_commands.h"
#include "sessions/session_options.h"
#include "sessions/startup_options.h"
#include "sessions/workspace_commands.h"
#include "sessions/workspace_store.h"
#include "settings/appearance.h"
#include "settings/settings_section_registry.h"
#include "settings/settings_window.h"
#include "textcompare/format_choice.h"

#include <QDir>
#include <QFutureWatcher>
#include <QMessageBox>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// program.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: The update function and the Help commands
// v0.2.32: Remote services
// v0.2.31: Archives and snapshots
// v0.0.15: The Hex Compare uses the formats of the program
// v0.0.12: File formats loaded and their dialog opened; the session of files by their format
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const QString toolbarOptions = QStringLiteral("tools.toolbar-options");

} // namespace

Program::Program(const QString& settingsFolder, const QString& settingsFile)
    : m_workspaces(std::make_unique<WorkspaceStore>(settingsFolder))
{
    auto sessions = std::make_unique<FileSessionStore>(settingsFolder);
    m_sessions = sessions.get();
    m_windows = std::make_unique<WindowManager>(settingsFile, std::move(sessions));
    m_appearance = std::make_unique<Appearance>(m_windows->settings());
    m_placeServices = std::make_unique<PlaceServices>(*m_windows);
    m_remoteServices = std::make_unique<RemoteServices>(*m_windows, settingsFolder);
    connect(m_remoteServices.get(), &RemoteServices::loaded, this, &Program::startWhenLoaded);
    connect(m_remoteServices.get(), &RemoteServices::problemChanged, this, &Program::showProblem);
    m_sessionCommands = std::make_unique<SessionCommands>(*m_windows);
    m_workspaceCommands = std::make_unique<WorkspaceCommands>(*m_windows, *m_workspaces);
    const SessionOptions options = SessionOptions::load(m_windows->settings());
    m_sessions->setAutoSavedLimit(options.maximumAutoSaved);
    m_sessions->setSharedFile(options.sharedFile);

    FileFormatLibrary& formats = FileFormatLibrary::instance();
    connect(&formats, &FileFormatLibrary::problem, this, &Program::showProblem);
    formats.load(settingsFolder);
    setHexFormatProvider([] { return FileFormatLibrary::instance().formats(); });
    m_windows->setFileSessionTypeChooser(chooseFileSessionType);
    m_windows->setProgramCommand(command_ids::fileFormats, [](MainWindow* window) { openFileFormats(window); });
    m_windows->setProgramCommand(command_ids::options, [this](MainWindow* window) { showSettings(window); });
    m_windows->setProgramCommand(toolbarOptions, [this](MainWindow* window) {
        showSettings(window, settings_sections::commands);
    });
    m_updater = std::make_unique<Updater>(m_windows->settings());
    m_updateOffers = new UpdateOffers(*m_windows, *m_updater); // owned by the updater
    m_help = std::make_unique<HelpCommands>(*m_windows, *m_updater, [this](MainWindow* window) {
        showSettings(window, settings_sections::shortcuts);
    });
    m_argumentsHandler = [this](const ProgramStart& start) { openPaths(start); };
    connect(m_sessions, &FileSessionStore::loaded, this, &Program::startWhenLoaded);
    connect(m_workspaces.get(), &WorkspaceStore::loaded, this, &Program::startWhenLoaded);
    connect(m_sessions, &FileSessionStore::problemChanged, this, &Program::showProblem);
    connect(m_workspaces.get(), &WorkspaceStore::problemChanged, this, &Program::showProblem);
}

Program::~Program()
{
    // The commands use the windows until these are gone.
    m_windows->disconnect();
    m_remoteServices.reset();
    m_placeServices.reset();
    m_windows.reset();
    m_help.reset();
    m_updater.reset();
    places::closeAll();
    remote::closeConnections();
}

void Program::start(const ProgramStart& start)
{
    m_start = start;
    m_waiting = true;
    m_updater->startAutomaticChecks();
    startWhenLoaded();
}

void Program::startWhenLoaded()
{
    if (!m_waiting || !m_sessions->isLoaded() || !m_workspaces->isLoaded() || !m_remoteServices->isLoaded()) {
        return;
    }
    m_waiting = false;
    if (!m_start.arguments.isEmpty()) {
        m_argumentsHandler(m_start);
    } else if (!m_workspaceCommands->open(StartupOptions::load(m_windows->settings()).loadWorkspace)) {
        m_windows->openWindow();
    }
}

void Program::startAgain(const ProgramStart& start)
{
    if (m_waiting) {
        // The first start has not opened its window yet and opens one anyhow.
        if (m_start.arguments.isEmpty()) {
            m_start = start;
        } else if (!start.arguments.isEmpty()) {
            m_argumentsHandler(start);
        }
        return;
    }
    if (!start.activationToken.isEmpty()) {
        // Where Qt takes it from when a window is activated.
        qputenv("XDG_ACTIVATION_TOKEN", start.activationToken);
    }
    if (!start.arguments.isEmpty()) {
        m_argumentsHandler(start);
    } else if (m_windows->windows().isEmpty() || m_windows->tabOptions().newSessionsInNewWindow) {
        m_windows->openWindow();
    } else {
        m_windows->openHome(m_windows->windows().last());
    }
    if (!m_windows->windows().isEmpty()) {
        MainWindow* window = m_windows->windows().last();
        if (window->isMinimized()) {
            window->showNormal();
        }
        window->raise();
        window->activateWindow();
    }
}

void Program::openPaths(const ProgramStart& start)
{
    QStringList paths;
    for (const QString& argument : start.arguments) {
        if (!argument.startsWith(QLatin1Char('-'))) {
            paths.append(remote::absolutePath(argument, start.folder));
        }
    }
    if (paths.isEmpty()) {
        m_windows->openWindow();
        return;
    }
    // Which session fits depends on what the paths are, and only the disk knows.
    auto* watcher = new QFutureWatcher<SessionRecord>(this);
    connect(watcher, &QFutureWatcher<SessionRecord>::finished, this, [this, watcher] {
        const SessionRecord fitting = watcher->result();
        watcher->deleteLater();
        SessionRecord record = m_sessions->defaults(fitting.type);
        record.paths = fitting.paths;
        if (m_windows->openSession(record, SessionOrigin::New, nullptr) == nullptr && m_windows->windows().isEmpty()) {
            m_windows->openWindow();
        }
    });
    watcher->setFuture(QtConcurrent::run(sessionForPaths, paths, m_windows->fileSessionTypeChooser()));
}

SettingsWindow* Program::showSettings(MainWindow* window, const QString& section)
{
    if (m_settingsWindow == nullptr) {
        m_settingsWindow = new SettingsWindow({.windows = *m_windows,
                                               .appearance = *m_appearance,
                                               .sessions = *m_sessions,
                                               .workspaces = *m_workspaces},
                                              window);
        m_settingsWindow->setAttribute(Qt::WA_DeleteOnClose);
        m_settingsWindow->setModal(true);
    }
    if (!section.isEmpty()) {
        m_settingsWindow->showSection(section);
    }
    m_settingsWindow->show();
    m_settingsWindow->raise();
    m_settingsWindow->activateWindow();
    return m_settingsWindow;
}

void Program::showProblem(const QString& problem)
{
    if (problem.isEmpty()) {
        return;
    }
    QWidget* parent = m_windows->windows().isEmpty() ? nullptr : m_windows->windows().last();
    auto* box = new QMessageBox(QMessageBox::Warning, tr("Settings"), problem, QMessageBox::Ok, parent);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    // The last window can close while it is shown.
    box->setAttribute(Qt::WA_QuitOnClose, false);
    box->open();
}

} // namespace chrono_compare
