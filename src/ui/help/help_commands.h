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

#include <QObject>
#include <QPointer>
#include <QUrl>

#include <functional>

// --- Version ------------------------------------------------------------
// help_commands.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the three commands of the Help menu

namespace chrono_compare {

class AboutBox;
class MainWindow;
class Updater;
class WindowManager;

// The Help menu: Open the support page, Keyboard shortcuts... and About.... All three work in every view, so
// they are answered by the program, not by a view.
class HelpCommands : public QObject
{
    Q_OBJECT

public:
    // How a page is opened, and how Settings is opened on the keyboard shortcuts.
    using UrlOpener = std::function<bool(const QUrl& address)>;
    using ShortcutsOpener = std::function<void(MainWindow* window)>;

    HelpCommands(WindowManager& windows, Updater& updater, ShortcutsOpener showShortcuts);

    // The page that Open the support page shows.
    [[nodiscard]] static QUrl supportPage();

    // The one About window, over this window; it comes forward when it is open already.
    AboutBox* showAbout(MainWindow* window);
    AboutBox* aboutBox() const;

    // Tests only: where a page goes instead of the browser.
    void setUrlOpenerForTests(UrlOpener opener) { m_openUrl = std::move(opener); }

private:
    WindowManager& m_windows;
    Updater& m_updater;
    ShortcutsOpener m_showShortcuts;
    UrlOpener m_openUrl;
    QPointer<AboutBox> m_about;
};

} // namespace chrono_compare
