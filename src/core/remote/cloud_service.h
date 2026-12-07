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

#include "places/place.h"
#include "remote/remote_profile.h"

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <functional>

// --- Version ------------------------------------------------------------
// cloud_service.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// Where a cloud service is reached, and the number this program is registered under there.
struct CloudService
{
    QString name;
    QString registration; // empty: not available in this build
    QByteArray api;
    QByteArray content;
    QString authorizeUrl;
    QByteArray tokenUrl;
    QString scope;
    QString redirectHost; // as it is registered

    static CloudService of(ServiceType type);
    // For the tests, which have servers of their own.
    static void setForTests(ServiceType type, const CloudService& service);
};
bool isAvailable(ServiceType type);

// Shows the person the page where they sign in; false: they do not want to. Called on a worker thread.
using SignInPage = std::function<bool(const QString& service, const QUrl& page, const places::StopRequested&)>;
void setSignInPage(SignInPage page);

} // namespace chrono_compare::remote
