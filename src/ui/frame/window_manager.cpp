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

#include "frame/window_manager.h"

#include "frame/main_window.h"
#include "frame/memory_session_store.h"
#include "frame/session_tab_bar.h"
#include "frame/session_view_registry.h"
#include "sessions/child_session_settings.h"
#include "settings/program_scale.h"

#include <QApplication>
#include <QMessageBox>
#include <QSettings>

// --- Version ------------------------------------------------------------
// window_manager.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: exitCancelled, for the restart after an update
// v0.1.23: Every size follows the scale
// v0.0.15: A child in the place of another
// v0.0.13: A folder session passes settings on
// v0.0.9: Workspaces, program menus and the check before closing
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

constexpr const char* geometryKey = "window/geometry";
constexpr QSize firstSize(1100, 700);
constexpr QPoint nextWindowOffset(28, 28);

} // namespace

WindowManager::WindowManager(const QString& settingsFile, std::unique_ptr<SessionStore> store)
    : m_settingsFile(settingsFile)
    , m_settings(createSettings())
    , m_store(store ? std::move(store) : std::make_unique<MemorySessionStore>())
    , m_commandSettings(std::make_unique<CommandSettings>(CommandRegistry::instance(), createSettings()))
    , m_tabOptions(TabOptions::load(*m_settings))
{
}

WindowManager::~WindowManager()
{
    // The windows use the store and the settings, so they go first.
    qDeleteAll(std::exchange(m_windows, {}));
}

std::unique_ptr<QSettings> WindowManager::createSettings() const
{
    return m_settingsFile.isEmpty() ? std::make_unique<QSettings>()
                                    : std::make_unique<QSettings>(m_settingsFile, QSettings::IniFormat);
}

MainWindow* WindowManager::createWindow()
{
    auto* window = new MainWindow(*this);
    const QByteArray geometry = m_settings->value(QLatin1String(geometryKey)).toByteArray();
    if (!m_windows.isEmpty()) {
        const MainWindow* last = m_windows.last();
        window->resize(last->isMaximized() ? last->normalGeometry().size() : last->size());
        window->move(last->pos() + nextWindowOffset);
    } else if (geometry.isEmpty() || !window->restoreGeometry(geometry)) {
        window->resize(QSize(scaledSize(firstSize.width()), scaledSize(firstSize.height())));
    }
    m_windows.append(window);
    m_exitNoted = false;
    emit windowCreated(window);
    return window;
}

MainWindow* WindowManager::openWindow()
{
    MainWindow* window = createWindow();
    openHome(window);
    window->show();
    return window;
}

MainWindow* WindowManager::openWindow(const QList<SessionRecord>& records, int current, const QByteArray& geometry)
{
    MainWindow* window = createWindow();
    if (!geometry.isEmpty()) {
        window->restoreGeometry(geometry);
    }
    SessionView* currentView = nullptr;
    for (qsizetype index = 0; index < records.size(); ++index) {
        SessionView* view = SessionViewRegistry::instance().createView(records.at(index).type, *this, nullptr);
        if (view == nullptr) {
            continue;
        }
        window->addView(view);
        view->openRecord(records.at(index));
        view->markUnchanged();
        if (index == current) {
            currentView = view;
        }
    }
    if (window->views().isEmpty()) {
        openHome(window);
    } else if (currentView != nullptr) {
        window->setCurrentView(currentView);
    }
    window->show();
    return window;
}

void WindowManager::openHome(MainWindow* window)
{
    window->addView(SessionViewRegistry::instance().createView(SessionType::Home, *this, window));
}

MainWindow* WindowManager::windowOf(const SessionView* view) const
{
    for (MainWindow* window : m_windows) {
        if (view != nullptr && window->views().contains(view)) {
            return window;
        }
    }
    return nullptr;
}

SessionView* WindowManager::openSession(const SessionRecord& record, SessionOrigin origin, SessionView* requester)
{
    SessionView* view = SessionViewRegistry::instance().createView(record.type, *this, nullptr);
    if (view == nullptr) {
        return nullptr;
    }
    MainWindow* window = windowOf(requester);
    if (window == nullptr && !m_windows.isEmpty()) {
        window = m_windows.last();
    }
    SessionView* parent = origin == SessionOrigin::Child       ? requester
                        : origin == SessionOrigin::NextChild ? requester->parentView()
                                                             : nullptr;
    if (parent != nullptr) {
        view->setParentView(parent);
    }
    const bool inNewWindow = origin == SessionOrigin::Child ? m_tabOptions.childSessionsInNewWindow
                                                            : m_tabOptions.newSessionsInNewWindow;
    if (window != nullptr && (origin == SessionOrigin::Home || origin == SessionOrigin::NextChild)
        && windowOf(requester) == window) {
        window->replaceView(requester, view);
    } else {
        if (window == nullptr || inNewWindow) {
            window = createWindow();
        }
        window->addView(view);
        window->show();
    }
    view->openRecord(parent != nullptr
                         ? parent->childRecord(
                               withChildSettings(parent->sessionRecord(), record, m_store->defaults(record.type)))
                         : record);
    view->markUnchanged();
    return view;
}

void WindowManager::moveView(SessionView* view, MainWindow* window)
{
    MainWindow* source = windowOf(view);
    if (source == nullptr || source == window) {
        return;
    }
    MainWindow* target = window == nullptr ? createWindow() : window;
    source->takeView(view);
    target->addView(view);
    target->show();
    target->raise();
    target->activateWindow();
}

void WindowManager::windowClosed(MainWindow* window)
{
    m_settings->setValue(QLatin1String(geometryKey), window->saveGeometry());
    if (m_windows.size() == 1) {
        noteExiting();
    }
    m_windows.removeAll(window);
}

void WindowManager::windowEmptying(const MainWindow* window)
{
    if (m_windows.size() == 1 && m_windows.first() == window) {
        noteExiting();
    }
}

void WindowManager::noteExiting()
{
    if (!std::exchange(m_exitNoted, true)) {
        emit exiting();
    }
}

void WindowManager::replaceWindows(const std::function<void()>& open)
{
    const QList<MainWindow*> windows = m_windows;
    for (MainWindow* window : windows) {
        const CloseAnswer answer = window->queryCloseAll([this, open] { replaceWindows(open); });
        if (answer == CloseAnswer::Stay) {
            forgetCloseAnswers();
        }
        if (answer != CloseAnswer::Close) {
            return;
        }
    }
    // The new ones first, because the program ends with its last window.
    open();
    for (MainWindow* window : windows) {
        window->setCloseConfirmed();
        window->close();
    }
}

void WindowManager::exit()
{
    const QList<MainWindow*> windows = m_windows;
    if (windows.size() == 1) {
        windows.first()->close();
        return;
    }
    if (!m_exitConfirmed && m_tabOptions.warnWhenClosingMultipleWindows
        && QMessageBox::question(QApplication::activeWindow(), tr("Exit"),
                                 tr("Close all %n windows?", nullptr, static_cast<int>(windows.size())))
               != QMessageBox::Yes) {
        emit exitCancelled();
        return;
    }
    m_exitConfirmed = true;
    for (MainWindow* window : windows) {
        const CloseAnswer answer = window->queryCloseAll([this] { exit(); });
        if (answer == CloseAnswer::Stay) {
            forgetCloseAnswers();
        }
        if (answer != CloseAnswer::Close) {
            return;
        }
    }
    noteExiting();
    for (MainWindow* window : windows) {
        window->setCloseConfirmed();
        window->close();
    }
}

void WindowManager::forgetCloseAnswers()
{
    emit exitCancelled();
    m_exitConfirmed = false;
    for (MainWindow* window : std::as_const(m_windows)) {
        window->forgetCloseAnswers();
    }
}

void WindowManager::keepAutoSaved(const SessionView& view)
{
    const SessionRecord record = view.sessionRecord();
    const bool hasPaths = !record.paths.join(QString()).isEmpty();
    // A saved session is already kept under its name.
    if (newSessionTypes().contains(view.type()) && hasPaths && record.name.isEmpty()) {
        m_store->addAutoSaved(record);
    }
}

void WindowManager::setProgramCommand(const QString& id, ProgramCommand command, ProgramCommandState state)
{
    m_programCommands.insert(id, std::move(command));
    m_programCommandStates.insert(id, std::move(state));
}

std::optional<CommandState> WindowManager::programCommandState(const QString& id, MainWindow* window) const
{
    if (const ProgramCommandState state = m_programCommandStates.value(id)) {
        return state(window);
    }
    return m_programCommands.contains(id) || m_programMenus.contains(id) ? std::optional(CommandState{})
                                                                         : std::nullopt;
}

bool WindowManager::fillProgramMenu(const QString& id, MainWindow* window, QMenu& menu)
{
    const ProgramMenu fill = m_programMenus.value(id);
    if (!fill) {
        return false;
    }
    fill(window, menu);
    return true;
}

bool WindowManager::runProgramCommand(const QString& id, MainWindow* window)
{
    const ProgramCommand command = m_programCommands.value(id);
    if (!command) {
        return false;
    }
    command(window);
    return true;
}

void WindowManager::setTabOptions(const TabOptions& options)
{
    m_tabOptions = options;
    options.save(*m_settings);
    for (MainWindow* window : std::as_const(m_windows)) {
        window->applyTabOptions();
    }
}

} // namespace chrono_compare
