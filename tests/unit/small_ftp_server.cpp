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

#include "small_ftp_server.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// small_ftp_server.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace {

constexpr int pollTime = 20;

int listenOnThisComputer(int& port)
{
    const int descriptor = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    ::bind(descriptor, reinterpret_cast<const sockaddr*>(&address), sizeof address);
    ::listen(descriptor, 8);
    socklen_t size = sizeof address;
    ::getsockname(descriptor, reinterpret_cast<sockaddr*>(&address), &size);
    port = ntohs(address.sin_port);
    return descriptor;
}

bool isReady(int descriptor, const std::atomic<bool>& isEnding)
{
    while (!isEnding) {
        pollfd waited{descriptor, POLLIN, 0};
        if (::poll(&waited, 1, pollTime) > 0) {
            return true;
        }
    }
    return false;
}

void say(int descriptor, const QByteArray& line)
{
    const QByteArray text = line + "\r\n";
    ::send(descriptor, text.constData(), std::size_t(text.size()), MSG_NOSIGNAL);
}

} // namespace

SmallFtpServer::SmallFtpServer()
{
    m_listening = listenOnThisComputer(m_port);
    m_thread = std::thread([this] { run(); });
}

SmallFtpServer::~SmallFtpServer()
{
    m_isEnding = true;
    m_thread.join();
    for (std::thread& session : m_sessions) {
        session.join();
    }
    ::close(m_listening);
}

QMap<QByteArray, QByteArray> SmallFtpServer::files()
{
    const std::lock_guard lock(m_mutex);
    return m_files;
}

void SmallFtpServer::put(const QByteArray& name, const QByteArray& content)
{
    const std::lock_guard lock(m_mutex);
    m_files.insert(name, content);
}

void SmallFtpServer::run()
{
    while (isReady(m_listening, m_isEnding)) {
        const int descriptor = ::accept4(m_listening, nullptr, nullptr, SOCK_CLOEXEC);
        if (descriptor >= 0) {
            m_sessions.emplace_back([this, descriptor] {
                serve(descriptor);
                ::close(descriptor);
            });
        }
    }
}

QByteArray SmallFtpServer::answer(const QByteArray& command, const QByteArray& argument, QByteArray& from)
{
    const std::lock_guard lock(m_mutex);
    if (command == "USER") {
        return "331 and the password";
    }
    if (command == "PASS") {
        return argument == "right" ? "230 welcome" : "530 not logged in";
    }
    if (command == "PWD") {
        return "257 \"/home\"";
    }
    if (command == "CWD" || command == "TYPE" || command == "MKD" || command == "RMD" || command == "SITE") {
        return "250 done";
    }
    if (command == "FEAT") {
        return "211-Features:\r\n SIZE\r\n MLST type*;size*;modify*;\r\n MFMT\r\n211 End";
    }
    if (command == "MLST") {
        if (!m_files.contains(argument)) {
            return "550 no such file";
        }
        return "250-Listing\r\n type=file;size=" + QByteArray::number(m_files.value(argument).size())
            + ";modify=20260101120000; " + argument + "\r\n250 End";
    }
    if (command == "SIZE") {
        const QByteArray path = argument.startsWith('/') ? argument : "/home/" + argument;
        return m_files.contains(path) ? "213 " + QByteArray::number(m_files.value(path).size())
                                      : QByteArray("550 no such file");
    }
    if (command == "MFMT") {
        return "213 done";
    }
    if (command == "DELE") {
        return m_files.remove(argument) > 0 ? "250 done" : "550 no such file";
    }
    if (command == "RNFR") {
        from = argument;
        return m_files.contains(argument) ? "350 and to?" : "550 no such file";
    }
    if (command == "RNTO") {
        if (cannotReplace && m_files.contains(argument)) {
            return "553 exists";
        }
        m_files.insert(argument, m_files.take(from));
        return "250 done";
    }
    return "502 not known";
}

void SmallFtpServer::serve(int descriptor)
{
    if (isSilent) {
        while (!m_isEnding) {
            ::usleep(pollTime * 1000);
        }
        return;
    }
    say(descriptor, "220 ready");
    QByteArray read;
    QByteArray from;
    int dataListening = -1;
    while (isReady(descriptor, m_isEnding)) {
        QByteArray piece(1024, Qt::Uninitialized);
        const ssize_t count = ::recv(descriptor, piece.data(), std::size_t(piece.size()), 0);
        if (count <= 0) {
            break;
        }
        read += piece.left(count);
        bool isOver = false;
        for (qsizetype end = read.indexOf("\r\n"); end >= 0 && !isOver; end = read.indexOf("\r\n")) {
            const QByteArray line = read.first(end);
            read.remove(0, end + 2);
            const qsizetype space = line.indexOf(' ');
            const QByteArray command = (space < 0 ? line : line.first(space)).toUpper();
            const QByteArray argument = space < 0 ? QByteArray() : line.mid(space + 1);
            if (command == "QUIT") {
                isOver = true;
            } else if (command == "EPSV") {
                int port = 0;
                if (dataListening >= 0) {
                    ::close(dataListening);
                }
                dataListening = listenOnThisComputer(port);
                say(descriptor, "229 (|||" + QByteArray::number(port) + "|)");
            } else if (command == "MLSD" || command == "RETR" || command == "STOR") {
                if (!isReady(dataListening, m_isEnding)) {
                    break;
                }
                const int data = ::accept4(dataListening, nullptr, nullptr, SOCK_CLOEXEC);
                say(descriptor, "150 here it comes");
                const QByteArray path = "/home/" + argument;
                if (command == "STOR") {
                    QByteArray content;
                    while (isReady(data, m_isEnding)) {
                        const ssize_t got = ::recv(data, piece.data(), std::size_t(piece.size()), 0);
                        if (got <= 0) {
                            break;
                        }
                        content += piece.left(got);
                        if (endsInUpload && content.size() > 1000) {
                            isOver = true;
                            break;
                        }
                    }
                    put(path, content);
                } else {
                    QByteArray content;
                    const QMap<QByteArray, QByteArray> all = files();
                    if (command == "RETR") {
                        content = all.value(path);
                    } else {
                        for (auto it = all.cbegin(); it != all.cend(); ++it) {
                            content += "type=file;size=" + QByteArray::number(it.value().size())
                                + ";modify=20260101120000; " + it.key().mid(6) + "\r\n";
                        }
                    }
                    ::send(data, content.constData(), std::size_t(content.size()), MSG_NOSIGNAL);
                }
                ::close(data);
                if (!isOver) {
                    say(descriptor, "226 done");
                }
            } else {
                say(descriptor, answer(command, argument, from));
            }
        }
        if (isOver) {
            break;
        }
    }
    if (dataListening >= 0) {
        ::close(dataListening);
    }
}
