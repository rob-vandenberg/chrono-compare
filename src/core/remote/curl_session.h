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

#include "remote/remote_error.h"
#include "remote/remote_profile.h"
#include "remote/tls_check.h"

#include <QByteArray>
#include <QIODevice>

#include <functional>

#include <curl/curl.h>

// --- Version ------------------------------------------------------------
// curl_session.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

struct ConnectionSettings
{
    QString host;
    int port = 0;
    int readTimeout = 60; // seconds
    bool usesProxy = false;
    ProxyType proxyType = ProxyType::Http;
    QString proxyHost;
    int proxyPort = 0;
    QString proxyUser;
    QString proxyPassword;
    qint64 downloadLimit = 0; // bytes per second
    qint64 uploadLimit = 0;
    TlsVersion oldestTls = TlsVersion::Any;
    TlsVersion newestTls = TlsVersion::Any;
    QString clientCertificate;

    static ConnectionSettings of(const Profile& profile, const GlobalSettings& global);
};

// The usual port of a proxy, where none is given.
int proxyPortOf(const ConnectionSettings& settings);

// One connection through libcurl, for one thread at a time. Every transfer starts with begin(), which sets what all
// transfers share; then come the options of this one.
class CurlSession
{
public:
    explicit CurlSession(const ConnectionSettings& settings);
    ~CurlSession();
    CurlSession(const CurlSession&) = delete;
    CurlSession& operator=(const CurlSession&) = delete;

    void begin(const QByteArray& url, const char* protocols);
    CURL* handle() const { return m_curl; }
    const ConnectionSettings& settings() const { return m_settings; }
    TlsCheck& tls() { return m_tls; }
    void setProxyPassword(const QString& password) { m_settings.proxyPassword = password; }

    void addHeader(const QByteArray& header);
    void addCommand(const QByteArray& command); // to an FTP server, before the transfer
    void readFrom(QIODevice& body, qint64 size);
    void writeTo(QIODevice& body);
    // At most so many bytes; more is an error.
    void writeTo(QByteArray& body, qsizetype most);

    struct Result
    {
        CURLcode code = CURLE_OK;
        long response = 0;
        FileError error; // when the transfer itself failed
        QByteArray lastLine; // what the server said last
        QList<std::pair<QByteArray, QByteArray>> headers; // names in lower case
        QList<QByteArray> lines; // all it said, of an FTP server

        bool ok() const { return code == CURLE_OK; }
        QByteArray header(const char* name) const;
    };
    Result perform(const places::StopRequested& stop, const FileProgress& progress = {});

private:
    static std::size_t readBody(char* buffer, std::size_t size, std::size_t count, void* self);
    static int seekBody(void* self, curl_off_t offset, int origin);
    static std::size_t writeBody(char* data, std::size_t size, std::size_t count, void* self);
    static std::size_t readHeader(char* data, std::size_t size, std::size_t count, void* self);
    static int watch(void* self, curl_off_t downTotal, curl_off_t down, curl_off_t upTotal, curl_off_t up);
    static CURLcode prepareTls(CURL* curl, void* context, void* self);

    Result once(const places::StopRequested& stop, const FileProgress& progress);
    FileError errorOf(CURLcode code, const QByteArray& lastLine) const;

    ConnectionSettings m_settings;
    CURL* m_curl = nullptr;
    TlsCheck m_tls;
    curl_slist* m_headers = nullptr;
    curl_slist* m_commands = nullptr;
    QIODevice* m_source = nullptr;
    QIODevice* m_sink = nullptr;
    QByteArray* m_bytes = nullptr;
    qsizetype m_mostBytes = 0;
    QString m_writeProblem;
    bool m_isTooLong = false;
    const places::StopRequested* m_stop = nullptr;
    const FileProgress* m_progress = nullptr;
    QList<std::pair<QByteArray, QByteArray>> m_answer;
    QList<QByteArray> m_lines;
    QByteArray m_lastLine;
};

} // namespace chrono_compare::remote
