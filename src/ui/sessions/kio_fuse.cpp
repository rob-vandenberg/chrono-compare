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

#include "sessions/kio_fuse.h"

#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>

// --- Version ------------------------------------------------------------
// kio_fuse.cpp 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Initial release
namespace chrono_compare {

namespace {

// Long enough to type a password.
constexpr int waitMilliseconds = 5 * 60 * 1000;

} // namespace

PlacePath pathThroughKioFuse(const QString& address)
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return {.result = PlacePath::Result::NotInstalled, .problem = bus.lastError().message()};
    }
    QDBusMessage question =
        QDBusMessage::createMethodCall(QStringLiteral("org.kde.KIOFuse"), QStringLiteral("/org/kde/KIOFuse"),
                                       QStringLiteral("org.kde.KIOFuse.VFS"), QStringLiteral("mountUrl"));
    question.setArguments({address});
    const QDBusMessage answer = bus.call(question, QDBus::Block, waitMilliseconds);
    if (answer.type() == QDBusMessage::ReplyMessage && !answer.arguments().isEmpty()) {
        return {.result = PlacePath::Result::Reached, .path = answer.arguments().first().toString()};
    }
    const bool missing = QDBusError(answer).type() == QDBusError::ServiceUnknown;
    return {.result = missing ? PlacePath::Result::NotInstalled : PlacePath::Result::NotReached,
            .problem = answer.errorMessage()};
}

} // namespace chrono_compare
