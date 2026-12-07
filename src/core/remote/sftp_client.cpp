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

#include "remote/sftp_client.h"

#include "files/text_decoder.h"
#include "files/text_encoder.h"
#include "remote/remote_address.h"

#include <QThread>

#include <algorithm>

// --- Version ------------------------------------------------------------
// sftp_client.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr qsizetype pieceSize = 256 * 1024;
constexpr std::size_t mostItems = 2'000'000;
constexpr int sleepTime = 50; // milliseconds

PlaceItem itemOf(const QString& name, const LIBSSH2_SFTP_ATTRIBUTES& attributes)
{
    PlaceItem item;
    item.name = name;
    if (attributes.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS) {
        const unsigned long type = attributes.permissions & LIBSSH2_SFTP_S_IFMT;
        item.type = type == LIBSSH2_SFTP_S_IFDIR ? ItemType::Folder
            : type == LIBSSH2_SFTP_S_IFLNK       ? ItemType::Link
            : type == LIBSSH2_SFTP_S_IFREG       ? ItemType::File
            : type == 0                          ? ItemType::File
                                                 : ItemType::Other;
        item.permissions = quint32(attributes.permissions & 07777);
    }
    if ((attributes.flags & LIBSSH2_SFTP_ATTR_SIZE) && !item.isFolder()) {
        item.size = qint64(attributes.filesize);
    }
    if (attributes.flags & LIBSSH2_SFTP_ATTR_ACMODTIME) {
        item.modified = qint64(attributes.mtime) * 1000;
    }
    if (attributes.flags & LIBSSH2_SFTP_ATTR_UIDGID) {
        item.owner = QString::number(attributes.uid);
        item.group = QString::number(attributes.gid);
    }
    return item;
}

} // namespace

// An open file or folder of the server.
struct SftpClient::Handle
{
    SshConnection& connection;
    LIBSSH2_SFTP_HANDLE* handle = nullptr;

    Handle(SshConnection& over, const QByteArray& path, unsigned long flags, long mode, int type) : connection(over)
    {
        handle = over.untilDone([&] {
            return libssh2_sftp_open_ex(over.sftp(), path.constData(), static_cast<unsigned int>(path.size()), flags,
                                        mode, type);
        });
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() { close(); }

    int close()
    {
        if (!handle) {
            return 0;
        }
        LIBSSH2_SFTP_HANDLE* closing = std::exchange(handle, nullptr);
        return connection.untilDone([closing] { return libssh2_sftp_close_handle(closing); });
    }
};

SftpClient::SftpClient(const ClientSetup& setup) : m_setup(setup) {}

QByteArray SftpClient::encoded(const QString& path) const
{
    if (path.isEmpty()) {
        return ".";
    }
    TextEncoder encoder(m_setup.profile.encoding.isEmpty() ? QStringLiteral("UTF-8") : m_setup.profile.encoding, true);
    return encoder.valid() ? encoder.encode(path, {}) + encoder.finish() : path.toUtf8();
}

QString SftpClient::decoded(const QByteArray& name) const
{
    TextDecoder decoder(m_setup.profile.encoding.isEmpty() ? QStringLiteral("UTF-8") : m_setup.profile.encoding);
    return decoder.valid() ? decoder.decode(name, true) : QString::fromUtf8(name);
}

FileError SftpClient::connect()
{
    m_connection = std::make_unique<SshConnection>(m_setup, stop());
    return m_connection->open();
}

bool SftpClient::isAlive()
{
    m_connection->setStop(stop());
    return stat(".", LIBSSH2_SFTP_STAT).ok();
}

bool SftpClient::isBroken() const
{
    return !m_connection || m_connection->isBroken();
}

ClientAbilities SftpClient::abilities() const
{
    ClientAbilities abilities;
    abilities.makesLinks = true;
    return abilities;
}

FileError SftpClient::done(int code, const QString& path) const
{
    return code == 0 ? FileError{} : m_connection->error(path);
}

FileResult<PlaceItem> SftpClient::stat(const QByteArray& path, int kind)
{
    LIBSSH2_SFTP_ATTRIBUTES attributes = {};
    const int code = m_connection->untilDone([&] {
        return libssh2_sftp_stat_ex(m_connection->sftp(), path.constData(), static_cast<unsigned int>(path.size()),
                                    kind, &attributes);
    });
    if (code != 0) {
        return m_connection->error(decoded(path));
    }
    return itemOf(lastPartOf(decoded(path)), attributes);
}

QByteArray SftpClient::linkTarget(const QByteArray& path)
{
    QByteArray target(4096, Qt::Uninitialized);
    const int length = m_connection->untilDone([&] {
        return libssh2_sftp_symlink_ex(m_connection->sftp(), path.constData(), static_cast<unsigned int>(path.size()),
                                       target.data(), static_cast<unsigned int>(target.size()), LIBSSH2_SFTP_READLINK);
    });
    return length < 0 ? QByteArray() : target.left(length);
}

FileResult<PlaceItem> SftpClient::look(const QString& path, bool followLinks)
{
    m_connection->setStop(stop());
    const QByteArray name = encoded(path);
    FileResult<PlaceItem> item = stat(name, followLinks ? LIBSSH2_SFTP_STAT : LIBSSH2_SFTP_LSTAT);
    if (item.ok() && item.value->type == ItemType::Link) {
        item.value->linkTarget = linkTarget(name);
    }
    return item;
}

FileResult<std::vector<PlaceItem>> SftpClient::list(const QString& folder)
{
    m_connection->setStop(stop());
    const QByteArray path = encoded(folder);
    std::vector<PlaceItem> items;
    {
        const Handle opened(*m_connection, path, 0, 0, LIBSSH2_SFTP_OPENDIR);
        if (!opened.handle) {
            return m_connection->error(folder);
        }
        QByteArray name(4096, Qt::Uninitialized);
        QByteArray line(4096, Qt::Uninitialized);
        for (;;) {
            LIBSSH2_SFTP_ATTRIBUTES attributes = {};
            const int length = m_connection->untilDone([&] {
                return libssh2_sftp_readdir_ex(opened.handle, name.data(), std::size_t(name.size()), line.data(),
                                               std::size_t(line.size()), &attributes);
            });
            if (length == 0) {
                break;
            }
            if (length < 0) {
                return m_connection->error(folder);
            }
            const PlaceItem item = itemOf(decoded(name.left(length)), attributes);
            if (!isSafeName(item.name)) {
                continue;
            }
            if (items.size() >= mostItems) {
                return remoteError(RemoteText::tooManyItems());
            }
            items.push_back(item);
        }
    }
    for (PlaceItem& item : items) {
        if (item.type == ItemType::Link) {
            item.linkTarget = linkTarget(encoded(joined(folder, item.name)));
        }
    }
    return items;
}

// Waits as long as the limit asks; false when it is cancelled.
bool SftpClient::keepToLimit(qint64 bytes, qint64 limit, QElapsedTimer& clock) const
{
    while (limit > 0 && bytes * 1000 / limit > clock.elapsed()) {
        if (shouldStop(stop())) {
            return false;
        }
        QThread::msleep(sleepTime);
    }
    return true;
}

FileError SftpClient::download(const QString& path, QFile& target, const FileProgress& progress)
{
    m_connection->setStop(stop());
    Handle opened(*m_connection, encoded(path), LIBSSH2_FXF_READ, 0, LIBSSH2_SFTP_OPENFILE);
    if (!opened.handle) {
        return m_connection->error(path);
    }
    LIBSSH2_SFTP_ATTRIBUTES attributes = {};
    m_connection->untilDone([&] { return libssh2_sftp_fstat_ex(opened.handle, &attributes, 0); });
    const qint64 total = qint64(attributes.filesize);
    const qint64 limit = qint64(m_setup.profile.downloadLimit) * 125;
    QElapsedTimer clock;
    clock.start();
    QByteArray piece(pieceSize, Qt::Uninitialized);
    qint64 bytes = 0;
    for (;;) {
        const ssize_t read = m_connection->untilDone(
            [&] { return libssh2_sftp_read(opened.handle, piece.data(), std::size_t(piece.size())); });
        if (read < 0) {
            return m_connection->error(path);
        }
        if (read == 0) {
            return {};
        }
        if (target.write(piece.constData(), read) != read) {
            return remoteError(target.errorString());
        }
        bytes += read;
        if (progress) {
            progress(bytes, total);
        }
        if (shouldStop(stop()) || !keepToLimit(bytes, limit, clock)) {
            return cancelled();
        }
    }
}

FileError SftpClient::upload(const QString& path, const QString& file, const PlaceItem& item,
                             const FileProgress& progress)
{
    m_connection->setStop(stop());
    QFile source(file);
    if (!source.open(QIODevice::ReadOnly)) {
        return remoteError(source.errorString());
    }
    const QByteArray name = encoded(path);
    // Private until it has its own permissions; never over something that is there.
    Handle opened(*m_connection, name, LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT | LIBSSH2_FXF_EXCL, 0600,
                  LIBSSH2_SFTP_OPENFILE);
    if (!opened.handle) {
        return m_connection->error(path);
    }
    const qint64 total = source.size();
    const qint64 limit = qint64(m_setup.profile.uploadLimit) * 125;
    QElapsedTimer clock;
    clock.start();
    qint64 bytes = 0;
    for (;;) {
        const QByteArray piece = source.read(pieceSize);
        if (piece.isEmpty()) {
            if (source.error() != QFileDevice::NoError) {
                return remoteError(source.errorString());
            }
            break;
        }
        for (qsizetype sent = 0; sent < piece.size();) {
            const ssize_t written = m_connection->untilDone([&] {
                return libssh2_sftp_write(opened.handle, piece.constData() + sent, std::size_t(piece.size() - sent));
            });
            if (written < 0) {
                return m_connection->error(path);
            }
            sent += written;
        }
        bytes += piece.size();
        if (progress) {
            progress(bytes, total);
        }
        if (shouldStop(stop()) || !keepToLimit(bytes, limit, clock)) {
            return cancelled();
        }
    }
    // Not every server can; its answer does not count.
    m_connection->untilDone([&] { return libssh2_sftp_fsync(opened.handle); });
    if (opened.close() != 0) {
        return m_connection->error(path);
    }
    const FileResult<PlaceItem> there = stat(name, LIBSSH2_SFTP_STAT);
    if (!there.ok()) {
        return there.error;
    }
    if (there.value->size != total) {
        return remoteError(RemoteText::notWhole());
    }
    if (item.permissions == 0) {
        return setPermissions(path, 0644);
    }
    return {};
}

FileError SftpClient::makeFolder(const QString& path)
{
    m_connection->setStop(stop());
    const QByteArray name = encoded(path);
    return done(m_connection->untilDone([&] {
        return libssh2_sftp_mkdir_ex(m_connection->sftp(), name.constData(), static_cast<unsigned int>(name.size()),
                                     0777);
    }),
                path);
}

FileError SftpClient::removeFile(const QString& path)
{
    m_connection->setStop(stop());
    const QByteArray name = encoded(path);
    return done(m_connection->untilDone([&] {
        return libssh2_sftp_unlink_ex(m_connection->sftp(), name.constData(), static_cast<unsigned int>(name.size()));
    }),
                path);
}

FileError SftpClient::removeFolder(const QString& path)
{
    m_connection->setStop(stop());
    const QByteArray name = encoded(path);
    return done(m_connection->untilDone([&] {
        return libssh2_sftp_rmdir_ex(m_connection->sftp(), name.constData(), static_cast<unsigned int>(name.size()));
    }),
                path);
}

FileError SftpClient::rename(const QString& from, const QString& to, bool mayReplace)
{
    m_connection->setStop(stop());
    const QByteArray source = encoded(from);
    const QByteArray target = encoded(to);
    const auto sourceSize = static_cast<unsigned int>(source.size());
    const auto targetSize = static_cast<unsigned int>(target.size());
    if (mayReplace) {
        const int code = m_connection->untilDone([&] {
            return libssh2_sftp_posix_rename_ex(m_connection->sftp(), source.constData(), std::size_t(source.size()),
                                                target.constData(), std::size_t(target.size()));
        });
        if (code == 0 || m_connection->isBroken()) {
            return done(code, to);
        }
    }
    return done(m_connection->untilDone([&] {
        return libssh2_sftp_rename_ex(m_connection->sftp(), source.constData(), sourceSize, target.constData(),
                                      targetSize, 0);
    }),
                to);
}

FileError SftpClient::setModified(const QString& path, qint64 modified)
{
    m_connection->setStop(stop());
    const QByteArray name = encoded(path);
    LIBSSH2_SFTP_ATTRIBUTES attributes = {};
    attributes.flags = LIBSSH2_SFTP_ATTR_ACMODTIME;
    // The protocol has 32 bits, without a sign.
    attributes.mtime = static_cast<unsigned long>(std::clamp<qint64>(modified / 1000, 0, 0xFFFFFFFFLL));
    attributes.atime = attributes.mtime;
    return done(m_connection->untilDone([&] {
        return libssh2_sftp_stat_ex(m_connection->sftp(), name.constData(), static_cast<unsigned int>(name.size()),
                                    LIBSSH2_SFTP_SETSTAT, &attributes);
    }),
                path);
}

FileError SftpClient::setPermissions(const QString& path, quint32 permissions)
{
    m_connection->setStop(stop());
    const QByteArray name = encoded(path);
    LIBSSH2_SFTP_ATTRIBUTES attributes = {};
    attributes.flags = LIBSSH2_SFTP_ATTR_PERMISSIONS;
    attributes.permissions = permissions & 07777;
    return done(m_connection->untilDone([&] {
        return libssh2_sftp_stat_ex(m_connection->sftp(), name.constData(), static_cast<unsigned int>(name.size()),
                                    LIBSSH2_SFTP_SETSTAT, &attributes);
    }),
                path);
}

FileError SftpClient::makeLink(const QString& path, const QByteArray& target)
{
    m_connection->setStop(stop());
    const QByteArray name = encoded(path);
    QByteArray to = target;
    return done(m_connection->untilDone([&] {
        return libssh2_sftp_symlink_ex(m_connection->sftp(), name.constData(), static_cast<unsigned int>(name.size()),
                                       to.data(), static_cast<unsigned int>(to.size()), LIBSSH2_SFTP_SYMLINK);
    }),
                path);
}

} // namespace chrono_compare::remote
