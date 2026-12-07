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

#include "remote/remote_client.h"
#include "remote/ssh_connection.h"

// --- Version ------------------------------------------------------------
// sftp_client.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

class SftpClient : public RemoteClient
{
public:
    explicit SftpClient(const ClientSetup& setup);

    FileError connect() override;
    bool isAlive() override;
    bool isBroken() const override;
    ClientAbilities abilities() const override;
    FileResult<PlaceItem> look(const QString& path, bool followLinks) override;
    FileResult<std::vector<PlaceItem>> list(const QString& folder) override;
    FileError download(const QString& path, QFile& target, const FileProgress& progress) override;
    FileError upload(const QString& path, const QString& file, const PlaceItem& item,
                     const FileProgress& progress) override;
    FileError makeFolder(const QString& path) override;
    FileError removeFile(const QString& path) override;
    FileError removeFolder(const QString& path) override;
    FileError rename(const QString& from, const QString& to, bool mayReplace) override;
    FileError setModified(const QString& path, qint64 modified) override;
    FileError setPermissions(const QString& path, quint32 permissions) override;
    FileError makeLink(const QString& path, const QByteArray& target) override;

private:
    struct Handle;

    QByteArray encoded(const QString& path) const;
    QString decoded(const QByteArray& name) const;
    FileResult<PlaceItem> stat(const QByteArray& path, int kind);
    QByteArray linkTarget(const QByteArray& path);
    FileError done(int code, const QString& path) const;
    bool keepToLimit(qint64 bytes, qint64 limit, QElapsedTimer& clock) const;

    ClientSetup m_setup;
    std::unique_ptr<SshConnection> m_connection;
};

} // namespace chrono_compare::remote
