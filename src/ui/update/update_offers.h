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

// --- Version ------------------------------------------------------------
// update_offers.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the offer window over the active main window

namespace chrono_compare {

class MainWindow;
class UpdateAvailableDialog;
class Updater;
class WindowManager;

// Shows what the update finds. There are several main windows: the offer window appears once, over the window the
// person is working in, and when asked for in the About window it comes forward at once. An update found by the
// automatic check waits until a main window is on screen and no dialog box waits for an answer.
class UpdateOffers : public QObject
{
    Q_OBJECT

public:
    UpdateOffers(WindowManager& windows, Updater& updater);

    UpdateAvailableDialog* dialog() const;

    // The main window the person works in: the active one, or the latest.
    [[nodiscard]] static MainWindow* activeMainWindow(WindowManager& windows);

private:
    void offer(bool byHand);
    void offerWaiting();
    void quit();

    WindowManager& m_windows;
    Updater& m_updater;
    QPointer<UpdateAvailableDialog> m_dialog;
    bool m_waiting = false; // an update found by an automatic check is waiting to be shown
};

} // namespace chrono_compare
