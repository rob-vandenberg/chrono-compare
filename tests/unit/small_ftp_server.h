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

#include <QByteArray>
#include <QHash>
#include <QMap>

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

// --- Version ------------------------------------------------------------
// small_ftp_server.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

// A server on this computer that knows as much of FTP as the tests need. Its files are in memory.
class SmallFtpServer
{
public:
    SmallFtpServer();
    ~SmallFtpServer();
    SmallFtpServer(const SmallFtpServer&) = delete;
    SmallFtpServer& operator=(const SmallFtpServer&) = delete;

    int port() const { return m_port; }
    QMap<QByteArray, QByteArray> files();
    void put(const QByteArray& name, const QByteArray& content);

    std::atomic<bool> endsInUpload = false; // the connection breaks off in the middle of a file
    std::atomic<bool> cannotReplace = false; // nothing is renamed over something else
    std::atomic<bool> isSilent = false; // it takes connections, and says nothing

private:
    void run();
    void serve(int descriptor);
    QByteArray answer(const QByteArray& command, const QByteArray& argument, QByteArray& from);

    int m_listening = -1;
    int m_port = 0;
    std::atomic<bool> m_isEnding = false;
    std::mutex m_mutex;
    QMap<QByteArray, QByteArray> m_files; // by their whole path
    std::thread m_thread;
    std::vector<std::thread> m_sessions;
};
