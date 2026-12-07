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

#include "remote/cloud_service.h"
#include "remote/http_client.h"
#include "remote/remote_client.h"

#include <QElapsedTimer>

#include <optional>

// --- Version ------------------------------------------------------------
// cloud_sign_in.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// The keys of a cloud service (OAuth 2 with PKCE): the person signs in in their own browser, which brings the answer to
// a port of this computer. What lasts is kept as a password is.
class CloudSignIn
{
public:
    CloudSignIn(const ClientSetup& setup, HttpClient& http);

    // A key that holds now; signs in when there is none.
    FileResult<QByteArray> accessKey(const StopRequested& stop);
    void forgetAccessKey() { m_access.clear(); }

private:
    FileResult<QByteArray> signIn(const StopRequested& stop);
    FileError exchange(const QList<QPair<QByteArray, QByteArray>>& form, const StopRequested& stop);

    ClientSetup m_setup;
    CloudService m_service;
    HttpClient& m_http;
    QByteArray m_access;
    QElapsedTimer m_since;
    qint64 m_holds = 0; // milliseconds
    QString m_refresh;
};

// What the browser brings to the port: the value the service gave, or nothing.
std::optional<QByteArray> codeOfAnswer(const QByteArray& request, const QByteArray& state);

} // namespace chrono_compare::remote
