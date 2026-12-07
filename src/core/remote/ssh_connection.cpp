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

#include "remote/ssh_connection.h"

#include "remote/remote_login.h"

#include <QCoreApplication>
#include <QFile>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include <poll.h>

// --- Version ------------------------------------------------------------
// ssh_connection.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr int usualPort = 22;
constexpr int pollTime = 100; // milliseconds
constexpr int mostAgentKeys = 4; // servers end the connection after some more
constexpr int endingTime = 500; // milliseconds

class SshText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::SshConnection)

public:
    static QString passphrase(const QString& file) { return tr("The passphrase of the SSH key \"%1\":").arg(file); }
    static QString noSftp() { return tr("The server does not offer SFTP."); }
    static QString noKeyFile(const QString& file) { return tr("The SSH key \"%1\" cannot be read.").arg(file); }
};

ConnectionSettings connectionOf(const ClientSetup& setup)
{
    ConnectionSettings settings = ConnectionSettings::of(setup.profile, setup.global);
    if (settings.port == 0) {
        settings.port = usualPort;
    }
    settings.usesProxy = settings.usesProxy && settings.proxyType != ProxyType::FtpUserAtHost;
    return settings;
}

QString nameOfKeyType(int type)
{
    switch (type) {
    case LIBSSH2_HOSTKEY_TYPE_RSA:
        return QStringLiteral("ssh-rsa");
    case LIBSSH2_HOSTKEY_TYPE_ECDSA_256:
        return QStringLiteral("ecdsa-sha2-nistp256");
    case LIBSSH2_HOSTKEY_TYPE_ECDSA_384:
        return QStringLiteral("ecdsa-sha2-nistp384");
    case LIBSSH2_HOSTKEY_TYPE_ECDSA_521:
        return QStringLiteral("ecdsa-sha2-nistp521");
    case LIBSSH2_HOSTKEY_TYPE_ED25519:
        return QStringLiteral("ssh-ed25519");
    default:
        return QStringLiteral("other");
    }
}

// Whether a private key needs a passphrase.
bool isEncrypted(const QByteArray& key)
{
    if (key.contains("ENCRYPTED")) {
        return true;
    }
    static const QByteArray begin = "-----BEGIN OPENSSH PRIVATE KEY-----";
    if (!key.startsWith(begin)) {
        return false;
    }
    // "openssh-key-v1", a null, and the length and the name of the cipher.
    const QByteArray data = QByteArray::fromBase64(key.mid(begin.size(), 200).simplified());
    return !data.mid(15, 8).endsWith("none");
}

void answerQuestions(const char*, int, const char*, int, int count, const LIBSSH2_USERAUTH_KBDINT_PROMPT*,
                     LIBSSH2_USERAUTH_KBDINT_RESPONSE* answers, void** abstract)
{
    const auto* password = static_cast<const QByteArray*>(*abstract);
    for (int i = 0; i < count; ++i) {
        // The library frees it.
        answers[i].text = static_cast<char*>(std::malloc(std::size_t(password->size()) + 1));
        if (answers[i].text) {
            std::memcpy(answers[i].text, password->constData(), std::size_t(password->size()) + 1);
            answers[i].length = static_cast<unsigned int>(password->size());
        }
    }
}

} // namespace

SshConnection::SshConnection(const ClientSetup& setup, const StopRequested& stop)
    : m_setup(setup)
    , m_stop(stop)
    , m_transport(connectionOf(setup))
{
}

SshConnection::~SshConnection()
{
    if (!m_session) {
        return;
    }
    // A server that no longer answers is not waited for.
    m_stop = {};
    QElapsedTimer ending;
    ending.start();
    const auto shortly = [this, &ending](const auto& call) {
        while (call() == LIBSSH2_ERROR_EAGAIN && !m_isBroken && ending.elapsed() < endingTime) {
            pollfd waited{m_socket, short(POLLIN), 0};
            ::poll(&waited, 1, pollTime);
        }
    };
    if (m_sftp) {
        shortly([this] { return libssh2_sftp_shutdown(m_sftp); });
    }
    shortly([this] { return libssh2_session_disconnect(m_session, "Goodbye"); });
    if (libssh2_session_free(m_session) == LIBSSH2_ERROR_EAGAIN) {
        shortly([this] { return libssh2_session_free(m_session); });
    }
}

void SshConnection::startWaiting()
{
    m_waiting.start();
    m_givenUp = {};
}

bool SshConnection::waitForServer()
{
    if (shouldStop(m_stop)) {
        // In the middle of something, so it cannot be used for anything else.
        m_isBroken = true;
        m_givenUp = cancelled();
        return false;
    }
    if (m_waiting.elapsed() > qint64(m_transport.settings().readTimeout) * 1000) {
        m_isBroken = true;
        m_givenUp = remoteError(RemoteText::noAnswer(m_transport.settings().host));
        return false;
    }
    pollfd waited{m_socket, 0, 0};
    const int directions = libssh2_session_block_directions(m_session);
    waited.events = short(((directions & LIBSSH2_SESSION_BLOCK_INBOUND) ? POLLIN : 0)
                          | ((directions & LIBSSH2_SESSION_BLOCK_OUTBOUND) ? POLLOUT : 0));
    if (waited.events == 0) {
        waited.events = POLLIN;
    }
    ::poll(&waited, 1, pollTime);
    return true;
}

FileError SshConnection::error(const QString& path) const
{
    if (!m_givenUp.ok()) {
        return m_givenUp;
    }
    const int code = libssh2_session_last_errno(m_session);
    if (code == LIBSSH2_ERROR_SFTP_PROTOCOL && m_sftp) {
        switch (libssh2_sftp_last_error(m_sftp)) {
        case LIBSSH2_FX_NO_SUCH_FILE:
        case LIBSSH2_FX_NO_SUCH_PATH:
            return makeFileError(FileErrorKind::NotFound, path);
        case LIBSSH2_FX_PERMISSION_DENIED:
        case LIBSSH2_FX_WRITE_PROTECT:
            return makeFileError(FileErrorKind::PermissionDenied, path);
        case LIBSSH2_FX_FILE_ALREADY_EXISTS:
            return makeFileError(FileErrorKind::AlreadyExists, path);
        case LIBSSH2_FX_NO_SPACE_ON_FILESYSTEM:
        case LIBSSH2_FX_QUOTA_EXCEEDED:
            return makeFileError(FileErrorKind::DiskFull, path);
        case LIBSSH2_FX_DIR_NOT_EMPTY:
            return makeFileError(FileErrorKind::FolderNotEmpty, path);
        case LIBSSH2_FX_NOT_A_DIRECTORY:
            return makeFileError(FileErrorKind::NotFound, path);
        case LIBSSH2_FX_OP_UNSUPPORTED:
            return makeFileError(FileErrorKind::Other, path);
        default:
            return makeFileError(FileErrorKind::InputOutput, path);
        }
    }
    char* words = nullptr;
    int length = 0;
    libssh2_session_last_error(m_session, &words, &length, 0);
    if (code == LIBSSH2_ERROR_SOCKET_SEND || code == LIBSSH2_ERROR_SOCKET_RECV
        || code == LIBSSH2_ERROR_SOCKET_DISCONNECT || code == LIBSSH2_ERROR_SOCKET_TIMEOUT) {
        return remoteError(RemoteText::connectionLost());
    }
    return remoteError(RemoteText::serverSaid(plainWords(QByteArray(words, length))));
}

FileError SshConnection::open()
{
    static std::once_flag prepared;
    std::call_once(prepared, [] { libssh2_init(0); });
    if (m_transport.settings().usesProxy) {
        if (const std::optional<QString> password = proxyPassword(m_setup, m_stop)) {
            m_transport.setProxyPassword(*password);
        }
    }
    // Only the connection, also through a proxy; nothing is sent.
    const ConnectionSettings& settings = m_transport.settings();
    m_transport.begin("http://" + settings.host.toUtf8() + ':' + QByteArray::number(settings.port) + '/', "http");
    curl_easy_setopt(m_transport.handle(), CURLOPT_CONNECT_ONLY, 1L);
    if (const CurlSession::Result result = m_transport.perform(m_stop); !result.ok()) {
        return result.error;
    }
    if (curl_easy_getinfo(m_transport.handle(), CURLINFO_ACTIVESOCKET, &m_socket) != CURLE_OK
        || m_socket == CURL_SOCKET_BAD) {
        return remoteError(RemoteText::cannotConnect(settings.host));
    }
    m_session = libssh2_session_init_ex(nullptr, nullptr, nullptr, &m_password);
    if (!m_session) {
        return remoteError(RemoteText::cannotConnect(settings.host));
    }
    libssh2_session_set_blocking(m_session, 0);
    libssh2_keepalive_config(m_session, 0, 30);
    // The kind of key that is known comes first, so that a second one of the server is not taken for a change.
    const QString server = settings.host + QLatin1Char(':') + QString::number(settings.port);
    const QByteArray known = trust::knownOf(trust::Kind::HostKey, server).type.toLatin1();
    if (!known.isEmpty() && known != "other") {
        QByteArrayList methods;
        if (known == "ssh-rsa") {
            methods = {"rsa-sha2-512", "rsa-sha2-256", "ssh-rsa"};
        } else {
            methods = {known};
        }
        for (const char* other : {"ssh-ed25519", "ecdsa-sha2-nistp256", "ecdsa-sha2-nistp384", "ecdsa-sha2-nistp521",
                                  "rsa-sha2-512", "rsa-sha2-256", "ssh-rsa"}) {
            if (!methods.contains(other)) {
                methods.append(other);
            }
        }
        libssh2_session_method_pref(m_session, LIBSSH2_METHOD_HOSTKEY, methods.join(',').constData());
    }
    if (untilDone([this] { return libssh2_session_handshake(m_session, m_socket); }) != 0) {
        m_isBroken = true;
        return error({});
    }
    if (FileError problem = checkHostKey(); !problem.ok()) {
        return problem;
    }
    if (FileError problem = logInToServer(); !problem.ok()) {
        return problem;
    }
    m_sftp = untilDone([this] { return libssh2_sftp_init(m_session); });
    if (!m_sftp) {
        return m_givenUp.ok() ? remoteError(SshText::noSftp()) : m_givenUp;
    }
    return {};
}

FileError SshConnection::checkHostKey()
{
    std::size_t size = 0;
    int type = 0;
    const char* key = libssh2_session_hostkey(m_session, &size, &type);
    const char* hash = libssh2_hostkey_hash(m_session, LIBSSH2_HOSTKEY_HASH_SHA256);
    if (!key || !hash) {
        return remoteError(RemoteText::notTrusted());
    }
    trust::Question question;
    question.kind = trust::Kind::HostKey;
    question.server = m_transport.settings().host + QLatin1Char(':') + QString::number(m_transport.settings().port);
    question.type = nameOfKeyType(type);
    question.fingerprint = QLatin1String("SHA256:")
        + QString::fromLatin1(QByteArray(hash, 32).toBase64(QByteArray::OmitTrailingEquals));
    if (!trust::isTrusted(question, m_stop)) {
        return shouldStop(m_stop) ? cancelled() : remoteError(RemoteText::notTrusted());
    }
    return {};
}

FileError SshConnection::logInToServer()
{
    // The keys come first; only when none of them is accepted a password is asked.
    QByteArray methods;
    if (!m_setup.profile.user.isEmpty()) {
        const QByteArray user = m_setup.profile.user.toUtf8();
        const char* list = untilDone([this, &user] {
            return libssh2_userauth_list(m_session, user.constData(), static_cast<unsigned int>(user.size()));
        });
        if (!list) {
            return libssh2_userauth_authenticated(m_session) ? FileError{} : error({});
        }
        methods = list;
        if (methods.split(',').contains("publickey")) {
            bool agreed = false;
            if (FileError problem = tryKeyFile(user, agreed); !problem.ok() || agreed) {
                return problem;
            }
            if (tryAgent(user)) {
                return {};
            }
            if (!m_givenUp.ok()) {
                return m_givenUp;
            }
        }
        const QByteArrayList offered = methods.split(',');
        if (!offered.contains("password") && !offered.contains("keyboard-interactive")) {
            return remoteError(RemoteText::loginRefused());
        }
    }
    return logIn(m_setup, m_stop, true, [this, &methods](const QString& user, const QString& password) {
        return tryLogin(user, password, methods);
    });
}

FileError SshConnection::tryKeyFile(const QByteArray& user, bool& agreed)
{
    const QString path = m_setup.global.sshKeyFile;
    if (path.isEmpty()) {
        return {};
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024) {
        return remoteError(SshText::noKeyFile(path));
    }
    const bool needsPassphrase = isEncrypted(file.readAll().trimmed());
    std::optional<QString> tried;
    for (int attempt = 0; attempt < 3; ++attempt) {
        QByteArray passphrase;
        if (needsPassphrase) {
            credentials::Question question;
            question.key = QLatin1String("ssh-key:") + path;
            question.prompt = SshText::passphrase(path);
            const std::optional<credentials::Answer> answer
                = credentials::password(question, true, tried, m_stop);
            if (!answer) {
                return shouldStop(m_stop) ? cancelled() : FileError{};
            }
            tried = answer->password;
            passphrase = answer->password.toUtf8();
        }
        const QByteArray name = QFile::encodeName(path);
        const int code = untilDone([&] {
            return libssh2_userauth_publickey_fromfile_ex(m_session, user.constData(),
                                                          static_cast<unsigned int>(user.size()), nullptr,
                                                          name.constData(), passphrase.constData());
        });
        agreed = code == 0;
        if (agreed || !m_givenUp.ok()) {
            return m_givenUp;
        }
        // Only a key that could not be opened is asked about again.
        if (!needsPassphrase || code != LIBSSH2_ERROR_FILE) {
            return {};
        }
    }
    return {};
}

bool SshConnection::tryAgent(const QByteArray& user)
{
    const std::unique_ptr<LIBSSH2_AGENT, decltype(&libssh2_agent_free)> agent(libssh2_agent_init(m_session),
                                                                              &libssh2_agent_free);
    if (!agent || libssh2_agent_connect(agent.get()) != 0) {
        return false;
    }
    bool agreed = false;
    if (libssh2_agent_list_identities(agent.get()) == 0) {
        libssh2_agent_publickey* identity = nullptr;
        libssh2_agent_publickey* previous = nullptr;
        for (int count = 0; count < mostAgentKeys && !agreed && m_givenUp.ok()
             && libssh2_agent_get_identity(agent.get(), &identity, previous) == 0;
             ++count) {
            agreed = untilDone([&] { return libssh2_agent_userauth(agent.get(), user.constData(), identity); }) == 0;
            previous = identity;
        }
    }
    libssh2_agent_disconnect(agent.get());
    return agreed;
}

FileError SshConnection::tryLogin(const QString& user, const QString& password, const QByteArray& methods)
{
    const QByteArray name = user.toUtf8();
    const auto length = static_cast<unsigned int>(name.size());
    QByteArray offered = methods;
    if (offered.isEmpty()) {
        const char* list
            = untilDone([&] { return libssh2_userauth_list(m_session, name.constData(), length); });
        if (!list) {
            return libssh2_userauth_authenticated(m_session) ? FileError{} : error({});
        }
        offered = list;
    }
    m_password = password.toUtf8();
    int code = LIBSSH2_ERROR_AUTHENTICATION_FAILED;
    if (offered.split(',').contains("password")) {
        code = untilDone([&] {
            return libssh2_userauth_password_ex(m_session, name.constData(), length, m_password.constData(),
                                                static_cast<unsigned int>(m_password.size()), nullptr);
        });
    } else if (offered.split(',').contains("keyboard-interactive")) {
        code = untilDone([&] {
            return libssh2_userauth_keyboard_interactive_ex(m_session, name.constData(), length, &answerQuestions);
        });
    }
    m_password.fill('\0');
    m_password.clear();
    if (code == 0) {
        return {};
    }
    if (!m_givenUp.ok()) {
        return m_givenUp;
    }
    if (code == LIBSSH2_ERROR_AUTHENTICATION_FAILED || code == LIBSSH2_ERROR_PUBLICKEY_UNVERIFIED) {
        return makeFileError(FileErrorKind::PermissionDenied, {});
    }
    return error({});
}

} // namespace chrono_compare::remote
