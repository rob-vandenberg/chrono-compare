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

#include "remote/cloud_sign_in.h"

#include <QJsonObject>

// --- Version ------------------------------------------------------------
// onedrive_client.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

class OneDriveClient : public RemoteClient
{
public:
    explicit OneDriveClient(const ClientSetup& setup);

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
    FileError setModified(const QString& path, qint64 modified) override;

private:
    QByteArray urlOf(const QString& path, const char* action = "") const;
    HttpAnswer send(HttpRequest request, const FileProgress& progress = {});
    HttpAnswer sendJson(const char* method, const QByteArray& url, const QJsonObject& json);

    ClientSetup m_setup;
    CloudService m_service;
    HttpClient m_http;
    CloudSignIn m_signIn;
};

} // namespace chrono_compare::remote
