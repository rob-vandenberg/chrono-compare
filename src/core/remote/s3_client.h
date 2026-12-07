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
#include "remote/s3_signature.h"

// --- Version ------------------------------------------------------------
// s3_client.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// Amazon S3 and the services that work the same way. A folder is what names with a / have in common, or an empty
// object whose name ends with /.
class S3Client : public RemoteClient
{
public:
    explicit S3Client(const ClientSetup& setup);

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
    using Parameters = QList<QPair<QByteArray, QByteArray>>;

    struct Object
    {
        QString bucket;
        QString key;
    };
    struct Call
    {
        QByteArray method = "GET";
        Object object;
        Parameters query;
        Parameters headers;
        QByteArray body;
        QIODevice* source = nullptr;
        qint64 sourceSize = 0;
        QByteArray bodyHash;
        QIODevice* sink = nullptr;
    };
    struct Listing
    {
        std::vector<PlaceItem> items; // with their keys as names
        QString next;
    };

    Object objectOf(const QString& path) const;
    HttpAnswer send(const Call& call, const FileProgress& progress = {});
    HttpAnswer sendOnce(const Call& call, const FileProgress& progress);
    static FileError errorOf(const HttpAnswer& answer);
    FileResult<Listing> listKeys(const Object& folder, bool deep, const QString& from, int most);
    FileResult<std::vector<PlaceItem>> listBuckets();
    FileError uploadInParts(const Object& object, QFile& source, const FileProgress& progress);
    FileError copyObject(const Object& from, const Object& to, qint64 size);
    FileError removeObject(const Object& object);
    void keepFolderOf(const Object& object);

    ClientSetup m_setup;
    HttpClient m_http;
    QByteArray m_scheme;
    S3Keys m_keys;
    QByteArray m_region;
    bool m_hasOwnEndpoint = false;
};

} // namespace chrono_compare::remote
