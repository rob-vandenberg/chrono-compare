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

#include "remote/http_client.h"
#include "remote/remote_client.h"

// --- Version ------------------------------------------------------------
// webdav_client.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// What a server answers to PROPFIND: its items with the paths of their addresses, still encoded.
struct WebDavItem
{
    QByteArray path;
    PlaceItem item;
};
FileResult<std::vector<WebDavItem>> parseMultistatus(const QByteArray& xml);

class WebDavClient : public RemoteClient
{
public:
    explicit WebDavClient(const ClientSetup& setup);

    FileError connect() override;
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

private:
    QByteArray urlOf(const QString& path, bool isFolder) const;
    HttpAnswer send(HttpRequest request, const FileProgress& progress = {});
    HttpAnswer propfind(const QString& path, bool isFolder, const char* depth);

    ClientSetup m_setup;
    QByteArray m_base; // without a / at the end
    HttpClient m_http;
    QString m_user;
    QString m_password;
    bool m_hasLogin = false;
    bool m_setsTimes = true; // some servers take a time with what is sent
};

} // namespace chrono_compare::remote
