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

#include "remote/remote_places.h"

#include "places/places.h"
#include "remote/dropbox_client.h"
#include "remote/ftp_client.h"
#include "remote/onedrive_client.h"
#include "remote/remote_address.h"
#include "remote/remote_place.h"
#include "remote/s3_client.h"
#include "remote/sftp_client.h"
#include "remote/svn_client.h"
#include "remote/webdav_client.h"

#include <QHash>

#include <mutex>

// --- Version ------------------------------------------------------------
// remote_places.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

struct Open
{
    std::mutex mutex;
    QHash<QString, std::shared_ptr<RemotePlace>> places;
};

Open& open()
{
    static Open all;
    return all;
}

FileResult<std::shared_ptr<places::Place>> openService(const QString& container, const StopRequested&)
{
    const std::lock_guard lock(open().mutex);
    if (const std::shared_ptr<RemotePlace> known = open().places.value(container)) {
        return std::shared_ptr<places::Place>(known);
    }
    const ResolvedProfile resolved = profileOfContainer(container);
    if (!resolved.profile) {
        return places::placeError(container, resolved.problem);
    }
    // What is kept under the name of a profile is found however the name was typed.
    const QString key = container.startsWith(QLatin1String("profile:"), Qt::CaseInsensitive)
        ? profileContainer(resolved.profile->name)
        : container;
    const ClientSetup setup{*resolved.profile, resolved.global, key};
    auto place = std::make_shared<RemotePlace>(container, setup.profile.connections, setup.profile,
                                               [setup] { return makeClient(setup); });
    open().places.insert(container, place);
    return std::shared_ptr<places::Place>(place);
}

} // namespace

std::unique_ptr<RemoteClient> makeClient(const ClientSetup& setup)
{
    switch (setup.profile.type) {
    case ServiceType::AmazonS3:
        return std::make_unique<S3Client>(setup);
    case ServiceType::Dropbox:
        return std::make_unique<DropboxClient>(setup);
    case ServiceType::OneDrive:
        return std::make_unique<OneDriveClient>(setup);
    case ServiceType::Subversion:
        return std::make_unique<SvnClient>(setup);
    case ServiceType::WebDav:
        return std::make_unique<WebDavClient>(setup);
    case ServiceType::Ftp:
        break;
    }
    if (setup.profile.protocol == FtpProtocol::Sftp) {
        return std::make_unique<SftpClient>(setup);
    }
    return std::make_unique<FtpClient>(setup);
}

void registerServices()
{
    for (const char* scheme :
         {"ftp", "ftps", "sftp", "svn", "svn+http", "svn+https", "svn+ssh", "profile"}) {
        places::registerScheme(QLatin1String(scheme), openService);
    }
}

void closeConnections()
{
    QHash<QString, std::shared_ptr<RemotePlace>> dropped;
    const std::lock_guard lock(open().mutex);
    dropped.swap(open().places);
}

} // namespace chrono_compare::remote
