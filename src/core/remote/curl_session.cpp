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

#include "remote/curl_session.h"

#include <QFile>

#include <algorithm>
#include <cerrno>
#include <mutex>
#include <utility>

// --- Version ------------------------------------------------------------
// curl_session.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr long connectTimeout = 30; // seconds

QByteArray proxyUrl(const ConnectionSettings& settings)
{
    return settings.proxyHost.toUtf8() + ':' + QByteArray::number(proxyPortOf(settings));
}

long oldestVersion(TlsVersion version)
{
    switch (version) {
    case TlsVersion::Tls10:
        return CURL_SSLVERSION_TLSv1_0;
    case TlsVersion::Tls11:
        return CURL_SSLVERSION_TLSv1_1;
    case TlsVersion::Tls13:
        return CURL_SSLVERSION_TLSv1_3;
    case TlsVersion::Any:
    case TlsVersion::Tls12:
        break;
    }
    return CURL_SSLVERSION_TLSv1_2;
}

long newestVersion(TlsVersion version)
{
    switch (version) {
    case TlsVersion::Tls10:
        return CURL_SSLVERSION_MAX_TLSv1_0;
    case TlsVersion::Tls11:
        return CURL_SSLVERSION_MAX_TLSv1_1;
    case TlsVersion::Tls12:
        return CURL_SSLVERSION_MAX_TLSv1_2;
    case TlsVersion::Any:
    case TlsVersion::Tls13:
        break;
    }
    return CURL_SSLVERSION_MAX_DEFAULT;
}

} // namespace

ConnectionSettings ConnectionSettings::of(const Profile& profile, const GlobalSettings& global)
{
    constexpr qint64 bytesPerKilobit = 125;
    ConnectionSettings settings;
    settings.host = profile.host;
    settings.port = profile.port;
    settings.readTimeout = profile.readTimeout;
    settings.usesProxy = profile.usesProxy && !profile.proxyHost.isEmpty();
    settings.proxyType = profile.proxyType;
    settings.proxyHost = profile.proxyHost;
    settings.proxyPort = profile.proxyPort;
    settings.proxyUser = profile.proxyUser;
    settings.downloadLimit = profile.downloadLimit * bytesPerKilobit;
    settings.uploadLimit = profile.uploadLimit * bytesPerKilobit;
    settings.oldestTls = profile.oldestTls;
    settings.newestTls = profile.newestTls;
    settings.clientCertificate = global.tlsCertificateFile;
    return settings;
}

int proxyPortOf(const ConnectionSettings& settings)
{
    if (settings.proxyPort != 0) {
        return settings.proxyPort;
    }
    switch (settings.proxyType) {
    case ProxyType::Http:
        return 8080;
    case ProxyType::FtpUserAtHost:
        return 21;
    case ProxyType::Socks4:
    case ProxyType::Socks5:
        break;
    }
    return 1080;
}

CurlSession::CurlSession(const ConnectionSettings& settings) : m_settings(settings)
{
    static std::once_flag prepared;
    std::call_once(prepared, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
    m_curl = curl_easy_init();
    m_tls.setServer(settings.host, settings.port);
}

CurlSession::~CurlSession()
{
    curl_easy_cleanup(m_curl);
    curl_slist_free_all(m_headers);
    curl_slist_free_all(m_commands);
}

void CurlSession::begin(const QByteArray& url, const char* protocols)
{
    curl_easy_reset(m_curl);
    curl_slist_free_all(std::exchange(m_headers, nullptr));
    curl_slist_free_all(std::exchange(m_commands, nullptr));
    m_source = nullptr;
    m_sink = nullptr;
    m_bytes = nullptr;
    m_mostBytes = 0;
    curl_easy_setopt(m_curl, CURLOPT_URL, url.constData());
    curl_easy_setopt(m_curl, CURLOPT_PROTOCOLS_STR, protocols);
    curl_easy_setopt(m_curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(m_curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(m_curl, CURLOPT_NETRC, long(CURL_NETRC_IGNORED));
    curl_easy_setopt(m_curl, CURLOPT_CONNECTTIMEOUT, connectTimeout);
    curl_easy_setopt(m_curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(m_curl, CURLOPT_LOW_SPEED_TIME, long(m_settings.readTimeout));
    curl_easy_setopt(m_curl, CURLOPT_SERVER_RESPONSE_TIMEOUT, long(m_settings.readTimeout));
    curl_easy_setopt(m_curl, CURLOPT_TCP_KEEPALIVE, 1L);
    curl_easy_setopt(m_curl, CURLOPT_USERAGENT, "ChronoCompare");
    curl_easy_setopt(m_curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(m_curl, CURLOPT_XFERINFOFUNCTION, &CurlSession::watch);
    curl_easy_setopt(m_curl, CURLOPT_XFERINFODATA, this);
    curl_easy_setopt(m_curl, CURLOPT_WRITEFUNCTION, &CurlSession::writeBody);
    curl_easy_setopt(m_curl, CURLOPT_WRITEDATA, this);
    curl_easy_setopt(m_curl, CURLOPT_READFUNCTION, &CurlSession::readBody);
    curl_easy_setopt(m_curl, CURLOPT_READDATA, this);
    curl_easy_setopt(m_curl, CURLOPT_SEEKFUNCTION, &CurlSession::seekBody);
    curl_easy_setopt(m_curl, CURLOPT_SEEKDATA, this);
    curl_easy_setopt(m_curl, CURLOPT_HEADERFUNCTION, &CurlSession::readHeader);
    curl_easy_setopt(m_curl, CURLOPT_HEADERDATA, this);
    curl_easy_setopt(m_curl, CURLOPT_MAX_RECV_SPEED_LARGE, curl_off_t(m_settings.downloadLimit));
    curl_easy_setopt(m_curl, CURLOPT_MAX_SEND_SPEED_LARGE, curl_off_t(m_settings.uploadLimit));

    // The certificate and its name are both checked by TlsCheck.
    curl_easy_setopt(m_curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(m_curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(m_curl, CURLOPT_SSL_CTX_FUNCTION, &CurlSession::prepareTls);
    curl_easy_setopt(m_curl, CURLOPT_SSL_CTX_DATA, this);
    if (const QByteArray certificates = systemCertificatesFile(); !certificates.isEmpty()) {
        curl_easy_setopt(m_curl, CURLOPT_CAINFO, certificates.constData());
    }
    curl_easy_setopt(m_curl, CURLOPT_SSLVERSION,
                     oldestVersion(m_settings.oldestTls) | newestVersion(m_settings.newestTls));
    if (!m_settings.clientCertificate.isEmpty()) {
        const QByteArray file = QFile::encodeName(m_settings.clientCertificate);
        curl_easy_setopt(m_curl, CURLOPT_SSLCERT, file.constData());
        curl_easy_setopt(m_curl, CURLOPT_SSLKEY, file.constData());
    }

    // Only the proxy of the profile, never one of the environment.
    curl_easy_setopt(m_curl, CURLOPT_PROXY, "");
    if (m_settings.usesProxy && m_settings.proxyType != ProxyType::FtpUserAtHost) {
        curl_easy_setopt(m_curl, CURLOPT_PROXY, proxyUrl(m_settings).constData());
        curl_easy_setopt(m_curl, CURLOPT_PROXYTYPE,
                         long(m_settings.proxyType == ProxyType::Socks4   ? CURLPROXY_SOCKS4A
                                  : m_settings.proxyType == ProxyType::Socks5 ? CURLPROXY_SOCKS5_HOSTNAME
                                                                              : CURLPROXY_HTTP));
        curl_easy_setopt(m_curl, CURLOPT_HTTPPROXYTUNNEL, 1L);
        curl_easy_setopt(m_curl, CURLOPT_SUPPRESS_CONNECT_HEADERS, 1L);
        if (!m_settings.proxyUser.isEmpty()) {
            curl_easy_setopt(m_curl, CURLOPT_PROXYUSERNAME, m_settings.proxyUser.toUtf8().constData());
            curl_easy_setopt(m_curl, CURLOPT_PROXYPASSWORD, m_settings.proxyPassword.toUtf8().constData());
        }
    }
}

void CurlSession::addHeader(const QByteArray& header)
{
    m_headers = curl_slist_append(m_headers, header.constData());
}

void CurlSession::addCommand(const QByteArray& command)
{
    m_commands = curl_slist_append(m_commands, command.constData());
}

void CurlSession::readFrom(QIODevice& body, qint64 size)
{
    m_source = &body;
    curl_easy_setopt(m_curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(m_curl, CURLOPT_INFILESIZE_LARGE, curl_off_t(size));
}

void CurlSession::writeTo(QIODevice& body)
{
    m_sink = &body;
}

void CurlSession::writeTo(QByteArray& body, qsizetype most)
{
    body.clear();
    m_bytes = &body;
    m_mostBytes = most;
}

QByteArray CurlSession::Result::header(const char* name) const
{
    for (const auto& [key, value] : headers) {
        if (key == name) {
            return value;
        }
    }
    return {};
}

std::size_t CurlSession::readBody(char* buffer, std::size_t size, std::size_t count, void* self)
{
    QIODevice* source = static_cast<CurlSession*>(self)->m_source;
    if (!source) {
        return 0;
    }
    const qint64 read = source->read(buffer, qint64(size * count));
    return read < 0 ? std::size_t(CURL_READFUNC_ABORT) : std::size_t(read);
}

int CurlSession::seekBody(void* self, curl_off_t offset, int origin)
{
    QIODevice* source = static_cast<CurlSession*>(self)->m_source;
    return source && origin == SEEK_SET && source->seek(offset) ? CURL_SEEKFUNC_OK : CURL_SEEKFUNC_FAIL;
}

std::size_t CurlSession::writeBody(char* data, std::size_t size, std::size_t count, void* self)
{
    auto* session = static_cast<CurlSession*>(self);
    const qsizetype bytes = qsizetype(size * count);
    if (session->m_sink) {
        if (session->m_sink->write(data, bytes) != bytes) {
            session->m_writeProblem = session->m_sink->errorString();
            return 0;
        }
    } else if (session->m_bytes) {
        if (session->m_bytes->size() + bytes > session->m_mostBytes) {
            session->m_isTooLong = true;
            return 0;
        }
        session->m_bytes->append(data, bytes);
    }
    return std::size_t(bytes);
}

std::size_t CurlSession::readHeader(char* data, std::size_t size, std::size_t count, void* self)
{
    constexpr qsizetype mostHeaders = 4096;
    auto* session = static_cast<CurlSession*>(self);
    QByteArray line(data, qsizetype(size * count));
    while (line.endsWith('\n') || line.endsWith('\r')) {
        line.chop(1);
    }
    if (line.isEmpty()) {
        return size * count;
    }
    if (session->m_lines.size() < mostHeaders) {
        session->m_lines.append(line);
    }
    if (line.startsWith("HTTP/")) {
        session->m_answer.clear();
    }
    session->m_lastLine = line;
    const qsizetype colon = line.indexOf(':');
    if (colon > 0 && session->m_answer.size() < mostHeaders) {
        session->m_answer.emplace_back(line.first(colon).trimmed().toLower(), line.mid(colon + 1).trimmed());
    }
    return size * count;
}

int CurlSession::watch(void* self, curl_off_t downTotal, curl_off_t down, curl_off_t upTotal, curl_off_t up)
{
    const auto* session = static_cast<const CurlSession*>(self);
    if (shouldStop(*session->m_stop)) {
        return 1;
    }
    if (*session->m_progress && (down > 0 || up > 0)) {
        (*session->m_progress)(down + up, downTotal + upTotal);
    }
    return 0;
}

CURLcode CurlSession::prepareTls(CURL* curl, void* context, void* self)
{
    Q_UNUSED(curl)
    static_cast<CurlSession*>(self)->m_tls.apply(context);
    return CURLE_OK;
}

CurlSession::Result CurlSession::once(const places::StopRequested& stop, const FileProgress& progress)
{
    char message[CURL_ERROR_SIZE] = {};
    m_stop = &stop;
    m_progress = &progress;
    m_writeProblem.clear();
    m_isTooLong = false;
    m_answer.clear();
    m_lines.clear();
    m_lastLine.clear();
    curl_easy_setopt(m_curl, CURLOPT_ERRORBUFFER, message);
    curl_easy_setopt(m_curl, CURLOPT_HTTPHEADER, m_headers);
    curl_easy_setopt(m_curl, CURLOPT_QUOTE, m_commands);
    Result result;
    result.code = curl_easy_perform(m_curl);
    curl_easy_setopt(m_curl, CURLOPT_ERRORBUFFER, nullptr);
    curl_easy_getinfo(m_curl, CURLINFO_RESPONSE_CODE, &result.response);
    result.headers = std::exchange(m_answer, {});
    result.lines = std::exchange(m_lines, {});
    result.lastLine = m_lastLine;
    if (result.code != CURLE_OK) {
        result.error = errorOf(result.code, m_lastLine);
    }
    m_stop = nullptr;
    m_progress = nullptr;
    return result;
}

CurlSession::Result CurlSession::perform(const places::StopRequested& stop, const FileProgress& progress)
{
    Result result;
    if (shouldStop(stop)) {
        result.code = CURLE_ABORTED_BY_CALLBACK;
        result.error = cancelled();
        return result;
    }
    m_tls.takeQuestion();
    result = once(stop, progress);
    const std::optional<trust::Question> question = m_tls.takeQuestion();
    if (result.ok() || !question) {
        return result;
    }
    // Nothing was sent or received yet.
    if (!trust::isTrusted(*question, stop)) {
        result.error = shouldStop(stop) ? cancelled() : remoteError(RemoteText::notTrusted());
        return result;
    }
    return once(stop, progress);
}

FileError CurlSession::errorOf(CURLcode code, const QByteArray& lastLine) const
{
    switch (code) {
    case CURLE_ABORTED_BY_CALLBACK:
        return cancelled();
    case CURLE_COULDNT_RESOLVE_HOST:
        return remoteError(RemoteText::cannotFindServer(m_settings.host));
    case CURLE_COULDNT_RESOLVE_PROXY:
        return remoteError(RemoteText::cannotFindServer(m_settings.proxyHost));
    case CURLE_COULDNT_CONNECT:
    case CURLE_PROXY:
        return remoteError(RemoteText::cannotConnect(m_settings.host));
    case CURLE_OPERATION_TIMEDOUT:
    case CURLE_FTP_ACCEPT_TIMEOUT:
        return remoteError(RemoteText::noAnswer(m_settings.host));
    case CURLE_LOGIN_DENIED:
        return makeFileError(FileErrorKind::PermissionDenied, {});
    case CURLE_PEER_FAILED_VERIFICATION:
        return remoteError(RemoteText::notTrusted());
    case CURLE_SSL_CONNECT_ERROR:
    case CURLE_USE_SSL_FAILED:
    case CURLE_SSL_CIPHER:
        return remoteError(RemoteText::noEncryption());
    case CURLE_SSL_CERTPROBLEM:
        return remoteError(QString::fromUtf8(curl_easy_strerror(code)));
    case CURLE_SEND_ERROR:
    case CURLE_RECV_ERROR:
    case CURLE_GOT_NOTHING:
    case CURLE_PARTIAL_FILE:
        return remoteError(RemoteText::connectionLost());
    case CURLE_WRITE_ERROR:
        if (m_isTooLong) {
            return remoteError(RemoteText::tooManyItems());
        }
        if (!m_writeProblem.isEmpty()) {
            return errno == ENOSPC ? makeFileError(FileErrorKind::DiskFull, {}) : remoteError(m_writeProblem);
        }
        break;
    case CURLE_REMOTE_FILE_NOT_FOUND:
        return makeFileError(FileErrorKind::NotFound, {});
    case CURLE_REMOTE_DISK_FULL:
        return makeFileError(FileErrorKind::DiskFull, {});
    default:
        break;
    }
    const QString said = plainWords(lastLine);
    return remoteError(said.isEmpty() ? QString::fromUtf8(curl_easy_strerror(code)) : RemoteText::serverSaid(said));
}

} // namespace chrono_compare::remote
