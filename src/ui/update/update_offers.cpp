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

#include "update/update_offers.h"

#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "help/about_box.h"
#include "update/update_available_dialog.h"
#include "update/updater.h"

#include <QApplication>
#include <QCoreApplication>
#include <QTimer>

// --- Version ------------------------------------------------------------
// update_offers.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the offer window over the active main window

namespace chrono_compare {

namespace {

// How often a found update looks again whether it can be shown.
constexpr int lookAgainMilliseconds = 1000;

} // namespace

UpdateOffers::UpdateOffers(WindowManager& windows, Updater& updater)
    : QObject(&updater)
    , m_windows(windows)
    , m_updater(updater)
{
    connect(&m_updater, &Updater::offered, this, &UpdateOffers::offer);
    // Restart after the install: the program closes and the new version starts after it.
    connect(&m_updater, &Updater::quitRequested, this, &UpdateOffers::quit);
    // The person kept a window or a changed session open: the program does not close, so it does not restart later.
    connect(&m_windows, &WindowManager::exitCancelled, &m_updater, &Updater::cancelRestart);
}

UpdateAvailableDialog* UpdateOffers::dialog() const
{
    return m_dialog;
}

MainWindow* UpdateOffers::activeMainWindow(WindowManager& windows)
{
    for (QWidget* widget = QApplication::activeWindow(); widget != nullptr; widget = widget->parentWidget()) {
        if (auto* main = qobject_cast<MainWindow*>(widget)) {
            return main;
        }
    }
    return windows.windows().isEmpty() ? nullptr : windows.windows().last();
}

void UpdateOffers::offer(bool byHand)
{
    MainWindow* window = activeMainWindow(m_windows);
    if (window == nullptr) {
        return;
    }
    if (m_dialog == nullptr) {
        m_dialog = new UpdateAvailableDialog(m_updater, window);
        // Its window closed with it: an offer nobody can see is put aside until the next check.
        connect(m_dialog, &QObject::destroyed, this, [this] {
            if (m_updater.state() == Updater::State::Available) {
                m_updater.putAside();
            }
        });
    } else if (!m_dialog->isVisible() && m_dialog->parentWidget() != window) {
        // It appears over the window the person works in.
        m_dialog->setParent(window, m_dialog->windowFlags());
    }
    if (byHand) {
        // Asked for in the About window: it closes and the update comes forward.
        for (const MainWindow* each : m_windows.windows()) {
            for (AboutBox* about : each->findChildren<AboutBox*>()) {
                about->close();
            }
        }
        m_waiting = false;
        m_dialog->show();
        m_dialog->raise();
        m_dialog->activateWindow();
        return;
    }
    if (!m_dialog->isVisible()) {
        m_waiting = true;
        offerWaiting();
    }
}

void UpdateOffers::offerWaiting()
{
    if (!m_waiting || m_updater.state() != Updater::State::Available || m_dialog == nullptr) {
        m_waiting = false;
        return;
    }
    MainWindow* window = activeMainWindow(m_windows);
    // Only while a main window is on screen and no other dialog box waits for an answer.
    if (window == nullptr || !window->isVisible() || window->isMinimized()
        || QApplication::activeModalWidget() != nullptr) {
        QTimer::singleShot(lookAgainMilliseconds, this, &UpdateOffers::offerWaiting);
        return;
    }
    m_waiting = false;
    if (m_dialog->parentWidget() != window && !m_dialog->isVisible()) {
        m_dialog->setParent(window, m_dialog->windowFlags());
    }
    m_dialog->showQuietly();
}

void UpdateOffers::quit()
{
    // The windows ask what they ask before they close; the last one closing ends the program.
    m_windows.exit();
}

} // namespace chrono_compare
