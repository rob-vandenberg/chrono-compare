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

#include "remote/http_client.h"

#include <QBuffer>
#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// http_client.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr qsizetype largestAnswer = qsizetype(128) * 1024 * 1024;

class HttpText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::HttpClient)

public:
    static QString status(int status) { return tr("The server answers with error %1.").arg(status); }
    static QString busy() { return tr("The server is too busy; try again later."); }
};

} // namespace

HttpAnswer HttpClient::send(const HttpRequest& request, const places::StopRequested& stop,
                            const FileProgress& progress)
{
    HttpAnswer answer;
    m_session.begin(request.url, "http,https");
    CURL* curl = m_session.handle();
    for (const QByteArray& header : request.headers) {
        m_session.addHeader(header);
    }
    QBuffer own;
    if (request.source) {
        m_session.readFrom(*request.source, request.sourceSize);
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, request.method.constData());
        m_session.addHeader("Expect:");
    } else if (!request.body.isEmpty()) {
        own.setData(request.body);
        own.open(QIODevice::ReadOnly);
        m_session.readFrom(own, request.body.size());
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, request.method.constData());
        m_session.addHeader("Expect:");
    } else if (request.method == "HEAD") {
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
    } else if (request.method == "POST" || request.method == "PUT") {
        // Without a body, but with a length.
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, 0L);
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, request.method.constData());
    } else if (request.method != "GET") {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, request.method.constData());
    }
    if (request.followsRedirects) {
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
    }
    if (request.usesLogin) {
        curl_easy_setopt(curl, CURLOPT_HTTPAUTH,
                         m_authentication != 0 ? m_authentication : long(CURLAUTH_BASIC | CURLAUTH_DIGEST));
        curl_easy_setopt(curl, CURLOPT_USERNAME, request.user.toUtf8().constData());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, request.password.toUtf8().constData());
    }
    // What comes with an error never goes into the file.
    if (request.sink) {
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        m_session.writeTo(*request.sink);
    } else {
        m_session.writeTo(answer.body, largestAnswer);
    }
    answer.result = m_session.perform(stop, progress);
    answer.status = int(answer.result.response);
    if (!answer.result.ok() && answer.result.code != CURLE_HTTP_RETURNED_ERROR) {
        answer.error = answer.result.error;
        return answer;
    }
    if (request.usesLogin && answer.status != 401) {
        long used = 0;
        if (curl_easy_getinfo(curl, CURLINFO_HTTPAUTH_USED, &used) == CURLE_OK && used != 0) {
            m_authentication = used;
        }
    }
    return answer;
}

FileError errorOfStatus(const HttpAnswer& answer)
{
    if (!answer.error.ok()) {
        return answer.error;
    }
    switch (answer.status) {
    case 401:
        return remoteError(RemoteText::loginRefused());
    case 403:
        return makeFileError(FileErrorKind::PermissionDenied, {});
    case 404:
    case 410:
        return makeFileError(FileErrorKind::NotFound, {});
    case 412:
        return makeFileError(FileErrorKind::AlreadyExists, {});
    case 507:
        return makeFileError(FileErrorKind::DiskFull, {});
    case 429:
    case 503:
        return remoteError(HttpText::busy());
    default:
        return remoteError(HttpText::status(answer.status));
    }
}

QByteArray encodedPath(const QString& path)
{
    return QUrl::toPercentEncoding(path, "/");
}

} // namespace chrono_compare::remote
