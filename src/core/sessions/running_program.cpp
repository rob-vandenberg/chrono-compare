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


#include "sessions/running_program.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QtEndian>

#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>

// --- Version ------------------------------------------------------------
// running_program.cpp 0.0.19

// --- Version history ----------------------------------------------------
// v0.0.19: The folder of this login by itself
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr quint32 largestMessage = 16 * 1024 * 1024; // more than a command line can be
constexpr int answerPatienceMilliseconds = 3000;
constexpr char answer = '+';

// The message is its length and then this.
QByteArray toBytes(const ProgramStart& start)
{
    QByteArray body;
    QDataStream stream(&body, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_5);
    stream << start.arguments << start.folder << start.activationToken;
    QByteArray message(sizeof(quint32), '\0');
    qToBigEndian(static_cast<quint32>(body.size()), message.data());
    return message + body;
}

bool fromBytes(const QByteArray& body, ProgramStart& start)
{
    QDataStream stream(body);
    stream.setVersion(QDataStream::Qt_6_5);
    stream >> start.arguments >> start.folder >> start.activationToken;
    return stream.status() == QDataStream::Ok;
}

bool toAddress(const QString& path, sockaddr_un& address)
{
    const QByteArray name = QFile::encodeName(path);
    address = {};
    address.sun_family = AF_UNIX;
    if (name.isEmpty() || name.size() >= static_cast<qsizetype>(sizeof(address.sun_path))) {
        return false;
    }
    std::copy(name.begin(), name.end(), address.sun_path);
    return true;
}

// Sends all of it and waits for the answer.
bool handOver(int descriptor, const QByteArray& message)
{
    const timeval patience{.tv_sec = answerPatienceMilliseconds / 1000, .tv_usec = 0};
    ::setsockopt(descriptor, SOL_SOCKET, SO_SNDTIMEO, &patience, sizeof(patience));
    qsizetype sent = 0;
    while (sent < message.size()) {
        const ssize_t count = ::send(descriptor, message.constData() + sent,
                                     static_cast<size_t>(message.size() - sent), MSG_NOSIGNAL);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return false;
        }
        sent += count;
    }
    pollfd waiting{.fd = descriptor, .events = POLLIN, .revents = 0};
    char received = 0;
    return ::poll(&waiting, 1, answerPatienceMilliseconds) == 1 && ::recv(descriptor, &received, 1, 0) == 1
        && received == answer;
}

// A folder only this person can enter, made when it is not there.
bool ensurePrivateFolder(const QByteArray& folder)
{
    if (::mkdir(folder.constData(), S_IRWXU) != 0 && errno != EEXIST) {
        return false;
    }
    struct stat status{};
    return ::lstat(folder.constData(), &status) == 0 && S_ISDIR(status.st_mode) && status.st_uid == ::getuid()
        && (status.st_mode & (S_IRWXG | S_IRWXO)) == 0;
}

} // namespace

struct RunningProgram::Connection
{
    FileDescriptor descriptor;
    QByteArray received{};
    std::unique_ptr<QSocketNotifier> notifier{};
};

RunningProgram::RunningProgram(const QString& socketPath, QObject* parent)
    : QObject(parent)
    , m_socketPath(socketPath)
{
}

RunningProgram::~RunningProgram()
{
    m_connections.clear();
    if (m_listening.valid()) {
        ::unlink(QFile::encodeName(m_socketPath).constData());
    }
}

QString RunningProgram::loginFolder()
{
    QByteArray folder = QFile::encodeName(qEnvironmentVariable("XDG_RUNTIME_DIR"));
    if (folder.isEmpty()) {
        folder = "/tmp/chrono-compare-" + QByteArray::number(::getuid());
    } else {
        folder += "/chrono-compare";
    }
    return ensurePrivateFolder(folder) ? QFile::decodeName(folder) : QString();
}

QString RunningProgram::standardSocketPath(const QString& settingsFolder)
{
    const QString folder = loginFolder();
    if (folder.isEmpty()) {
        return {};
    }
    const QByteArray own = qgetenv("WAYLAND_DISPLAY") + '\n' + qgetenv("DISPLAY") + '\n' + settingsFolder.toUtf8();
    const QByteArray hash = QCryptographicHash::hash(own, QCryptographicHash::Sha256).toHex().first(16);
    return folder + QLatin1Char('/') + QString::fromLatin1(hash) + QLatin1String(".socket");
}

RunningProgram::Role RunningProgram::begin(const ProgramStart& start)
{
    sockaddr_un address{};
    if (!toAddress(m_socketPath, address)) {
        return Role::Alone;
    }
    // One start at a time, so that of two at once the one is first and the other finds it. The lock goes with
    // the descriptor, also when the program is killed.
    const FileDescriptor lock(
        ::open(QFile::encodeName(m_socketPath + QStringLiteral(".lock")).constData(), O_RDWR | O_CREAT | O_CLOEXEC,
               S_IRUSR | S_IWUSR));
    if (!lock.valid() || ::flock(lock.get(), LOCK_EX) != 0) {
        return Role::Alone;
    }
    const FileDescriptor other(::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0));
    if (!other.valid()) {
        return Role::Alone;
    }
    if (::connect(other.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0) {
        return handOver(other.get(), toBytes(start)) ? Role::HandedOver : Role::Alone;
    }
    if (errno != ECONNREFUSED && errno != ENOENT) {
        return Role::Alone;
    }
    // Nobody listens: what is there was left by a program that was killed.
    ::unlink(address.sun_path);
    return listen() ? Role::First : Role::Alone;
}

bool RunningProgram::listen()
{
    sockaddr_un address{};
    FileDescriptor descriptor(::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0));
    if (!toAddress(m_socketPath, address) || !descriptor.valid()
        || ::bind(descriptor.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0
        || ::listen(descriptor.get(), SOMAXCONN) != 0) {
        return false;
    }
    m_listening = std::move(descriptor);
    m_notifier = new QSocketNotifier(m_listening.get(), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &RunningProgram::acceptConnection);
    return true;
}

void RunningProgram::acceptConnection()
{
    FileDescriptor descriptor(::accept4(m_listening.get(), nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK));
    ucred sender{};
    socklen_t size = sizeof(sender);
    // The folder is private already; a person's program obeys that person alone.
    if (!descriptor.valid() || ::getsockopt(descriptor.get(), SOL_SOCKET, SO_PEERCRED, &sender, &size) != 0
        || sender.uid != ::getuid()) {
        return;
    }
    const int number = descriptor.get();
    auto connection = std::make_shared<Connection>(std::move(descriptor));
    connection->notifier = std::make_unique<QSocketNotifier>(number, QSocketNotifier::Read);
    connect(connection->notifier.get(), &QSocketNotifier::activated, this, [this, number] { readFrom(number); });
    m_connections.insert(number, connection);
}

void RunningProgram::readFrom(int descriptor)
{
    const std::shared_ptr<Connection> connection = m_connections.value(descriptor);
    std::array<char, 65536> buffer{};
    const ssize_t count = ::recv(descriptor, buffer.data(), buffer.size(), 0);
    if (count < 0 && (errno == EAGAIN || errno == EINTR)) {
        return;
    }
    const auto end = [this, descriptor, &connection] {
        // This runs from the notifier's own signal.
        connection->notifier->setEnabled(false);
        connection->notifier.release()->deleteLater();
        m_connections.remove(descriptor);
    };
    if (count <= 0) {
        end();
        return;
    }
    QByteArray& received = connection->received;
    received.append(buffer.data(), count);
    if (received.size() < static_cast<qsizetype>(sizeof(quint32))) {
        return;
    }
    const auto length = qFromBigEndian<quint32>(received.constData());
    if (length > largestMessage) {
        end();
        return;
    }
    if (received.size() < static_cast<qsizetype>(sizeof(quint32) + length)) {
        return;
    }
    ProgramStart start;
    const bool understood = fromBytes(received.mid(sizeof(quint32), length), start);
    if (understood) {
        ::send(descriptor, &answer, 1, MSG_NOSIGNAL);
    }
    end();
    if (understood) {
        emit started(start);
    }
}

} // namespace chrono_compare
