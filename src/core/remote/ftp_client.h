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
#include "remote/ftp_listing.h"
#include "remote/remote_client.h"

// --- Version ------------------------------------------------------------
// ftp_client.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// FTP, and FTP encrypted with TLS.
class FtpClient : public RemoteClient
{
public:
    explicit FtpClient(const ClientSetup& setup);

    FileError connect() override;
    ClientAbilities abilities() const override;
    FileResult<PlaceItem> look(const QString& path, bool followLinks) override;
    FileResult<std::vector<PlaceItem>> list(const QString& folder) override;
    FileError download(const QString& path, QFile& target, const FileProgress& progress) override;
    bool keepsSize(const QString& path) const override { return !isAscii(path); }
    FileError upload(const QString& path, const QString& file, const PlaceItem& item,
                     const FileProgress& progress) override;
    FileError makeFolder(const QString& path) override;
    FileError removeFile(const QString& path) override;
    FileError removeFolder(const QString& path) override;
    FileError rename(const QString& from, const QString& to, bool mayReplace) override;
    FileError setModified(const QString& path, qint64 modified) override;
    FileError setPermissions(const QString& path, quint32 permissions) override;

private:
    using Result = CurlSession::Result;

    QByteArray encoded(const QString& name) const;
    QString decoded(const QByteArray& name) const;
    bool isAscii(const QString& path) const;
    QByteArray absolute(const QString& path) const; // in the bytes of the server
    QByteArray urlOf(const QString& path, bool isFolder) const;
    FileError checkName(const QString& path) const;
    void begin(const QString& path, bool isFolder);
    Result command(const QList<QByteArray>& commands);
    Result perform(const FileProgress& progress = {});
    static FileError errorOf(const Result& result);
    FtpListingClock clock() const;
    FileResult<std::vector<FtpEntry>> readListing(const QString& folder);
    FileResult<PlaceItem> follow(const QString& path, PlaceItem link);
    void fetchTime(const QString& path, PlaceItem& item);

    ClientSetup m_setup;
    CurlSession m_session;
    QString m_user;
    QString m_password;
    QByteArray m_entry; // the folder one is in after logging in
    QByteArrayList m_features;
    bool m_usesMlsd = false;
    bool m_usesMlst = false;
    bool m_setsTimes = true;
    bool m_setsPermissions = true;
};

} // namespace chrono_compare::remote
