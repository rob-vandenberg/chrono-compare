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

#include "remote/cloud_sign_in.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QUrlQuery>

#include <array>
#include <mutex>
#include <optional>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// cloud_sign_in.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr int answerPort = 53127; // part of what is registered
constexpr qint64 longestWait = 10 * 60 * 1000;
constexpr int pollTime = 200; // milliseconds
constexpr qsizetype largestRequest = 16 * 1024;
constexpr qint64 spareTime = 60 * 1000;

class SignInText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::CloudSignIn)

public:
    static QString notAvailable(const QString& service) { return tr("%1 is not available in this build.").arg(service); }
    static QString notSignedIn(const QString& service) { return tr("You are not signed in to %1.").arg(service); }
    static QString portInUse() { return tr("Another program waits for a sign-in on this computer."); }
    static QString done() { return tr("You are signed in. You can close this page."); }
    static QString failed() { return tr("The sign-in did not work."); }
};

struct Services
{
    std::mutex mutex;
    std::array<std::optional<CloudService>, 2> forTests;
    SignInPage page;
};

Services& services()
{
    static Services all;
    return all;
}

std::size_t indexOf(ServiceType type)
{
    return type == ServiceType::Dropbox ? 0 : 1;
}

QByteArray randomText(int bytes)
{
    QByteArray random(bytes, Qt::Uninitialized);
    for (char& byte : random) {
        byte = char(QRandomGenerator::system()->bounded(256));
    }
    return random.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

// A socket that closes itself.
struct Socket
{
    int descriptor = -1;

    explicit Socket(int opened) : descriptor(opened) {}
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    ~Socket()
    {
        if (descriptor >= 0) {
            ::close(descriptor);
        }
    }
};

bool waitFor(int descriptor, const StopRequested& stop, qint64 time)
{
    QElapsedTimer clock;
    clock.start();
    while (!shouldStop(stop) && clock.elapsed() < time) {
        pollfd waited{descriptor, POLLIN, 0};
        if (::poll(&waited, 1, pollTime) > 0) {
            return true;
        }
    }
    return false;
}

void answerBrowser(int descriptor, const QString& words)
{
    const QByteArray page = "<!doctype html><html><head><meta charset=\"utf-8\"></head><body><p>"
        + words.toHtmlEscaped().toUtf8() + "</p></body></html>";
    const QByteArray answer = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\n"
                              "Content-Length: "
        + QByteArray::number(page.size()) + "\r\n\r\n" + page;
    ::send(descriptor, answer.constData(), std::size_t(answer.size()), MSG_NOSIGNAL);
}

// Waits for the browser to come back with what the service gave.
QByteArray waitForCode(const Socket& listening, const QByteArray& state, const StopRequested& stop)
{
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < longestWait) {
        if (!waitFor(listening.descriptor, stop, longestWait - clock.elapsed())) {
            return {};
        }
        const Socket browser(::accept4(listening.descriptor, nullptr, nullptr, SOCK_CLOEXEC));
        if (browser.descriptor < 0) {
            continue;
        }
        QByteArray request;
        while (!request.contains("\r\n\r\n") && request.size() < largestRequest
               && waitFor(browser.descriptor, stop, 5000)) {
            QByteArray piece(2048, Qt::Uninitialized);
            const ssize_t read = ::recv(browser.descriptor, piece.data(), std::size_t(piece.size()), 0);
            if (read <= 0) {
                break;
            }
            request += piece.left(read);
        }
        // Whatever else comes to the port, such as a wish for an icon, is no answer.
        const std::optional<QByteArray> code = codeOfAnswer(request, state);
        answerBrowser(browser.descriptor, code && !code->isEmpty() ? SignInText::done() : SignInText::failed());
        if (code) {
            return *code;
        }
    }
    return {};
}

} // namespace

CloudService CloudService::of(ServiceType type)
{
    {
        const std::lock_guard lock(services().mutex);
        if (services().forTests[indexOf(type)]) {
            return *services().forTests[indexOf(type)];
        }
    }
    CloudService service;
    if (type == ServiceType::Dropbox) {
        service.name = QStringLiteral("Dropbox");
        service.registration = QStringLiteral(CHRONO_COMPARE_DROPBOX_KEY);
        service.api = "https://api.dropboxapi.com";
        service.content = "https://content.dropboxapi.com";
        service.authorizeUrl = QStringLiteral("https://www.dropbox.com/oauth2/authorize");
        service.tokenUrl = "https://api.dropboxapi.com/oauth2/token";
        service.redirectHost = QStringLiteral("127.0.0.1");
    } else {
        service.name = QStringLiteral("OneDrive");
        service.registration = QStringLiteral(CHRONO_COMPARE_ONEDRIVE_KEY);
        service.api = "https://graph.microsoft.com";
        service.content = service.api;
        service.authorizeUrl = QStringLiteral("https://login.microsoftonline.com/common/oauth2/v2.0/authorize");
        service.tokenUrl = "https://login.microsoftonline.com/common/oauth2/v2.0/token";
        service.scope = QStringLiteral("Files.ReadWrite offline_access");
        service.redirectHost = QStringLiteral("localhost");
    }
    return service;
}

void CloudService::setForTests(ServiceType type, const CloudService& service)
{
    const std::lock_guard lock(services().mutex);
    services().forTests[indexOf(type)] = service;
}

bool isAvailable(ServiceType type)
{
    return (type != ServiceType::Dropbox && type != ServiceType::OneDrive)
        || !CloudService::of(type).registration.isEmpty();
}

void setSignInPage(SignInPage page)
{
    const std::lock_guard lock(services().mutex);
    services().page = std::move(page);
}

std::optional<QByteArray> codeOfAnswer(const QByteArray& request, const QByteArray& state)
{
    // "GET /?code=...&state=... HTTP/1.1"
    const QByteArray line = request.left(request.indexOf("\r\n"));
    const QList<QByteArray> parts = line.split(' ');
    if (parts.size() != 3 || parts.at(0) != "GET") {
        return std::nullopt;
    }
    const QUrlQuery query(QUrl::fromEncoded(parts.at(1)));
    // Only who was given the state by us can answer.
    if (query.queryItemValue(QStringLiteral("state"), QUrl::FullyDecoded).toUtf8() != state) {
        return std::nullopt;
    }
    return query.queryItemValue(QStringLiteral("code"), QUrl::FullyDecoded).toUtf8();
}

CloudSignIn::CloudSignIn(const ClientSetup& setup, HttpClient& http)
    : m_setup(setup)
    , m_service(CloudService::of(setup.profile.type))
    , m_http(http)
{
}

FileError CloudSignIn::exchange(const QList<QPair<QByteArray, QByteArray>>& form, const StopRequested& stop)
{
    HttpRequest request;
    request.method = "POST";
    request.url = m_service.tokenUrl;
    request.headers = {"Content-Type: application/x-www-form-urlencoded"};
    QByteArrayList parts;
    for (const auto& [key, value] : form) {
        parts.append(key + '=' + value.toPercentEncoding());
    }
    request.body = parts.join('&');
    const HttpAnswer answer = m_http.send(request, stop);
    if (!answer.error.ok()) {
        return answer.error;
    }
    const QJsonObject json = QJsonDocument::fromJson(answer.body).object();
    const QByteArray access = json.value(QLatin1String("access_token")).toString().toUtf8();
    if (!answer.ok() || access.isEmpty() || access.contains('\n') || access.contains('\r')) {
        // 400: what lasted lasts no more.
        return answer.status == 400 || answer.status == 401 ? makeFileError(FileErrorKind::PermissionDenied, {})
                                                            : errorOfStatus(answer);
    }
    m_access = access;
    m_holds = qint64(json.value(QLatin1String("expires_in")).toDouble(3600)) * 1000;
    m_since.start();
    if (const QString refresh = json.value(QLatin1String("refresh_token")).toString(); !refresh.isEmpty()) {
        m_refresh = refresh;
        credentials::remember(m_setup.container, {}, refresh);
        // Beyond this run only in the password store.
        if (const std::shared_ptr<credentials::SecretStore> store = credentials::store()) {
            store->write(m_setup.container, m_setup.container, refresh, stop);
        }
    }
    return {};
}

FileResult<QByteArray> CloudSignIn::accessKey(const StopRequested& stop)
{
    if (m_service.registration.isEmpty()) {
        return remoteError(SignInText::notAvailable(m_service.name));
    }
    if (!m_access.isEmpty() && m_since.elapsed() + spareTime < m_holds) {
        return m_access;
    }
    // One thread at a time, so that the person signs in once.
    static std::mutex signingIn;
    const std::lock_guard oneAtATime(signingIn);
    if (const std::optional<credentials::Answer> known = credentials::remembered(m_setup.container)) {
        m_refresh = known->password;
    } else if (const std::shared_ptr<credentials::SecretStore> store = credentials::store()) {
        if (const std::optional<QString> secret = store->read(m_setup.container, stop)) {
            m_refresh = *secret;
            credentials::remember(m_setup.container, {}, *secret);
        }
    }
    if (!m_refresh.isEmpty()) {
        const FileError error = exchange({{"grant_type", "refresh_token"},
                                          {"refresh_token", m_refresh.toUtf8()},
                                          {"client_id", m_service.registration.toUtf8()}},
                                         stop);
        if (error.ok()) {
            return m_access;
        }
        if (error.kind != FileErrorKind::PermissionDenied) {
            return error;
        }
        m_refresh.clear();
    }
    return signIn(stop);
}

FileResult<QByteArray> CloudSignIn::signIn(const StopRequested& stop)
{
    SignInPage page;
    {
        const std::lock_guard lock(services().mutex);
        page = services().page;
    }
    if (!page) {
        return remoteError(SignInText::notSignedIn(m_service.name));
    }
    const Socket listening(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0));
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(answerPort);
    const int yes = 1;
    ::setsockopt(listening.descriptor, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    if (listening.descriptor < 0
        || ::bind(listening.descriptor, reinterpret_cast<const sockaddr*>(&address), sizeof address) != 0
        || ::listen(listening.descriptor, 4) != 0) {
        return remoteError(SignInText::portInUse());
    }
    const QByteArray verifier = randomText(48);
    const QByteArray state = randomText(24);
    const QByteArray redirect
        = "http://" + m_service.redirectHost.toUtf8() + ':' + QByteArray::number(answerPort) + '/';
    QUrl url(m_service.authorizeUrl);
    QUrlQuery query;
    const auto add = [&query](const char* key, const QByteArray& value) {
        query.addQueryItem(QLatin1String(key), QString::fromLatin1(value.toPercentEncoding()));
    };
    add("client_id", m_service.registration.toUtf8());
    add("response_type", "code");
    add("redirect_uri", redirect);
    add("state", state);
    add("code_challenge_method", "S256");
    add("code_challenge",
        QCryptographicHash::hash(verifier, QCryptographicHash::Sha256)
            .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    if (m_setup.profile.type == ServiceType::Dropbox) {
        add("token_access_type", "offline");
    }
    if (!m_service.scope.isEmpty()) {
        add("scope", m_service.scope.toUtf8());
    }
    url.setQuery(query);
    if (!page(m_service.name, url, stop)) {
        return shouldStop(stop) ? cancelled() : remoteError(SignInText::notSignedIn(m_service.name));
    }
    const QByteArray code = waitForCode(listening, state, stop);
    if (code.isEmpty()) {
        return shouldStop(stop) ? cancelled() : remoteError(SignInText::notSignedIn(m_service.name));
    }
    QList<QPair<QByteArray, QByteArray>> form{{"grant_type", "authorization_code"},
                                              {"code", code},
                                              {"client_id", m_service.registration.toUtf8()},
                                              {"redirect_uri", redirect},
                                              {"code_verifier", verifier}};
    const FileError error = exchange(form, stop);
    if (!error.ok()) {
        return error.kind == FileErrorKind::PermissionDenied ? remoteError(SignInText::notSignedIn(m_service.name))
                                                             : error;
    }
    return m_access;
}

} // namespace chrono_compare::remote
