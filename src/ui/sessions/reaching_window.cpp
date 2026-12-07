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

#include "sessions/reaching_window.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFutureWatcher>
#include <QProgressDialog>
#include <QTimer>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// reaching_window.cpp 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Initial release
namespace chrono_compare {

namespace {

constexpr int silentMilliseconds = 1000;

} // namespace

std::optional<QString> runWithReachingWindow(const QString& places, const std::function<QString()>& work)
{
    QFutureWatcher<QString> watcher;
    QEventLoop loop;
    bool canceled = false;
    QProgressDialog window(QCoreApplication::translate("chrono_compare::ReachingWindow", "Reaching %1...").arg(places),
                           QCoreApplication::translate("chrono_compare::ReachingWindow", "Cancel"), 0, 0);
    window.setWindowTitle(QCoreApplication::applicationName());
    window.setMinimumDuration(silentMilliseconds * 1000); // shown by the timer alone
    window.setAutoReset(false);
    window.setAutoClose(false);
    window.reset();
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &window, &QProgressDialog::show);
    QObject::connect(&window, &QProgressDialog::canceled, &loop, [&] {
        canceled = true;
        loop.quit();
    });
    QObject::connect(&watcher, &QFutureWatcher<QString>::finished, &loop, &QEventLoop::quit);
    watcher.setFuture(QtConcurrent::run(work));
    timer.start(silentMilliseconds);
    loop.exec();
    if (canceled) {
        return std::nullopt;
    }
    return watcher.result();
}

} // namespace chrono_compare
