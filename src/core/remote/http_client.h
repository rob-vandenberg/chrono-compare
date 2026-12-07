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

#include "remote/curl_session.h"

#include <QUrl>

// --- Version ------------------------------------------------------------
// http_client.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

struct HttpRequest
{
    QByteArray method = "GET";
    QByteArray url;
    QList<QByteArray> headers;
    QByteArray body;
    QIODevice* source = nullptr; // a body that is read piece by piece
    qint64 sourceSize = 0;
    QIODevice* sink = nullptr; // where the answer goes, when it is a file
    bool followsRedirects = false;
    QString user; // with the password, when the service asks for them itself
    QString password;
    bool usesLogin = false;
};

struct HttpAnswer
{
    FileError error; // when no answer came
    int status = 0;
    QByteArray body;
    CurlSession::Result result;

    bool ok() const { return error.ok() && status >= 200 && status < 300; }
    QByteArray header(const char* name) const { return result.header(name); }
};

// The same connection is used for what follows each other.
class HttpClient
{
public:
    explicit HttpClient(const ConnectionSettings& settings) : m_session(settings) {}

    HttpAnswer send(const HttpRequest& request, const places::StopRequested& stop, const FileProgress& progress = {});
    CurlSession& session() { return m_session; }

private:
    CurlSession m_session;
    long m_authentication = 0; // what the server wanted
};

// What an answer means for a file; the status in words, where nothing else is known.
FileError errorOfStatus(const HttpAnswer& answer);

// A path of a place as part of an address: every name encoded, the / kept.
QByteArray encodedPath(const QString& path);

} // namespace chrono_compare::remote
