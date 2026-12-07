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

#include "places/place.h"
#include "remote/credentials.h"
#include "remote/remote_error.h"
#include "remote/remote_profile.h"

#include <QFile>

#include <memory>
#include <vector>

// --- Version ------------------------------------------------------------
// remote_client.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

using places::ItemType;
using places::PlaceItem;
using places::StopRequested;

// What a protocol can do.
struct ClientAbilities
{
    bool isWritable = true;
    // A file appears under its name whole or not at all, so it needs no temporary name.
    bool uploadsWhole = false;
    bool setsTimes = true;
    bool setsPermissions = true;
    bool makesLinks = false;
};

// One connection to a service. It is used by one thread at a time, with the stop of that thread's work. Paths are
// those of a place: relative to where the service begins, or from its root with a / in front.
class RemoteClient
{
public:
    virtual ~RemoteClient() = default;

    void setStop(const StopRequested& stop) { m_stop = stop; }

    virtual FileError connect() = 0;
    // Whether the connection, unused for a while, still works.
    virtual bool isAlive() { return true; }
    // Whether it can be used after what went wrong.
    virtual bool isBroken() const { return false; }
    virtual ClientAbilities abilities() const = 0;

    // A link itself; followLinks: what it leads to, as far as that can be told.
    virtual FileResult<PlaceItem> look(const QString& path, bool followLinks) = 0;
    virtual FileResult<std::vector<PlaceItem>> list(const QString& folder) = 0;
    virtual FileError download(const QString& path, QFile& target, const FileProgress& progress) = 0;
    // Whether what is downloaded has the size the server says.
    virtual bool keepsSize(const QString& path) const
    {
        Q_UNUSED(path)
        return true;
    }
    // Whole and checked, or an error. The item gives its time and permissions, as far as they can be set on the way.
    virtual FileError upload(const QString& path, const QString& file, const PlaceItem& item,
                             const FileProgress& progress) = 0;
    virtual FileError makeFolder(const QString& path) = 0;
    virtual FileError removeFile(const QString& path) = 0;
    virtual FileError removeFolder(const QString& path) = 0; // an empty one
    // May fail where something has the name already, also when it is allowed to replace it.
    virtual FileError rename(const QString& from, const QString& to, bool mayReplace) = 0;
    virtual FileError setModified(const QString& path, qint64 modified)
    {
        Q_UNUSED(path)
        Q_UNUSED(modified)
        return remoteError(RemoteText::cannotSetTime());
    }
    virtual FileError setPermissions(const QString& path, quint32 permissions)
    {
        Q_UNUSED(path)
        Q_UNUSED(permissions)
        return remoteError(RemoteText::cannotSetPermissions());
    }
    virtual FileError makeLink(const QString& path, const QByteArray& target)
    {
        Q_UNUSED(path)
        Q_UNUSED(target)
        return remoteError(RemoteText::cannotMakeLinks());
    }

protected:
    const StopRequested& stop() const { return m_stop; }

private:
    StopRequested m_stop;
};

// What a client needs to know of its place.
struct ClientSetup
{
    Profile profile;
    GlobalSettings global;
    QString container; // what the password is kept under
};
std::unique_ptr<RemoteClient> makeClient(const ClientSetup& setup);

// The password of the proxy, where its profile names a user.
std::optional<QString> proxyPassword(const ClientSetup& setup, const StopRequested& stop);

} // namespace chrono_compare::remote
