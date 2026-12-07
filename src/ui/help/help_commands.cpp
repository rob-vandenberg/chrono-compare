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

#include "help/help_commands.h"

#include "frame/command_ids.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "help/about_box.h"
#include "update/release_check.h"
#include "update/updater.h"

#include <QDesktopServices>

// --- Version ------------------------------------------------------------
// help_commands.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the three commands of the Help menu

namespace chrono_compare {

HelpCommands::HelpCommands(WindowManager& windows, Updater& updater, ShortcutsOpener showShortcuts)
    : m_windows(windows)
    , m_updater(updater)
    , m_showShortcuts(std::move(showShortcuts))
    , m_openUrl([](const QUrl& address) { return QDesktopServices::openUrl(address); })
{
    // Without a state: always enabled, in every view.
    m_windows.setProgramCommand(command_ids::supportPage, [this](MainWindow*) { m_openUrl(supportPage()); });
    m_windows.setProgramCommand(command_ids::keyboardShortcuts, [this](MainWindow* window) {
        if (m_showShortcuts) {
            m_showShortcuts(window);
        }
    });
    m_windows.setProgramCommand(command_ids::about, [this](MainWindow* window) { showAbout(window); });
}

QUrl HelpCommands::supportPage()
{
    return repositoryPage;
}

AboutBox* HelpCommands::aboutBox() const
{
    return m_about;
}

AboutBox* HelpCommands::showAbout(MainWindow* window)
{
    if (m_about == nullptr) {
        m_about = new AboutBox(m_windows.settings(), m_updater, window);
    } else if (!m_about->isVisible() && window != nullptr && m_about->parentWidget() != window) {
        // It appears over the window the person works in.
        m_about->setParent(window, m_about->windowFlags());
    }
    m_about->show();
    m_about->raise();
    m_about->activateWindow();
    return m_about;
}

} // namespace chrono_compare
