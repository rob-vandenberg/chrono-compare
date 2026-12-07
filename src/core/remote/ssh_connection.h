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
#include "remote/remote_client.h"

#include <QElapsedTimer>

#include <memory>

#include <libssh2.h>
#include <libssh2_sftp.h>

// --- Version ------------------------------------------------------------
// ssh_connection.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// The connection SFTP runs over: to the server, also through a proxy, its key checked, and logged in. The calls of the
// library never wait themselves, so that everything can be cancelled.
class SshConnection
{
public:
    SshConnection(const ClientSetup& setup, const StopRequested& stop);
    ~SshConnection();
    SshConnection(const SshConnection&) = delete;
    SshConnection& operator=(const SshConnection&) = delete;

    FileError open();
    void setStop(const StopRequested& stop) { m_stop = stop; }
    LIBSSH2_SESSION* session() const { return m_session; }
    LIBSSH2_SFTP* sftp() const { return m_sftp; }
    bool isBroken() const { return m_isBroken; }

    // Calls until the library no longer says "again": its answer, or the reason it was given up.
    template <typename Call>
    auto untilDone(const Call& call) -> decltype(call())
    {
        startWaiting();
        for (;;) {
            auto answer = call();
            if (!isAgain(answer) || !waitForServer()) {
                return answer;
            }
        }
    }

    // What the last call went wrong with.
    FileError error(const QString& path) const;

private:
    template <typename Pointer>
    bool isAgain(Pointer* pointer) const
    {
        return pointer == nullptr && libssh2_session_last_errno(m_session) == LIBSSH2_ERROR_EAGAIN;
    }
    static bool isAgain(int code) { return code == LIBSSH2_ERROR_EAGAIN; }
    static bool isAgain(ssize_t code) { return code == LIBSSH2_ERROR_EAGAIN; }

    void startWaiting();
    bool waitForServer();
    FileError checkHostKey();
    FileError logInToServer();
    FileError tryLogin(const QString& user, const QString& password, const QByteArray& methods);
    bool tryAgent(const QByteArray& user);
    FileError tryKeyFile(const QByteArray& user, bool& agreed);

    ClientSetup m_setup;
    StopRequested m_stop;
    CurlSession m_transport;
    curl_socket_t m_socket = CURL_SOCKET_BAD;
    LIBSSH2_SESSION* m_session = nullptr;
    LIBSSH2_SFTP* m_sftp = nullptr;
    QElapsedTimer m_waiting;
    bool m_isBroken = false;
    FileError m_givenUp;
    QByteArray m_password; // for a server that asks its questions one by one
};

} // namespace chrono_compare::remote
