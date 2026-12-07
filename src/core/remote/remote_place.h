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

#include <condition_variable>
#include <mutex>

// --- Version ------------------------------------------------------------
// remote_place.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// A service as a folder tree. Its changes happen at once; a file is put in place whole, and the old one goes only
// after the new one is there.
class RemotePlace : public places::Place, public std::enable_shared_from_this<RemotePlace>
{
public:
    using ClientMaker = std::function<std::unique_ptr<RemoteClient>()>;

    RemotePlace(QString container, int connections, const Profile& profile, ClientMaker maker);
    ~RemotePlace() override;

    places::PlaceAbilities abilities() const override;
    FileResult<PlaceItem> look(const QString& inside, const StopRequested& stop) override;
    FileResult<PlaceItem> lookThrough(const QString& inside, const StopRequested& stop) override;
    FileResult<std::vector<PlaceItem>> list(const QString& inside, const StopRequested& stop) override;
    FileResult<places::LocalCopy> fetch(const QString& inside, const StopRequested& stop,
                                        const FileProgress& progress) override;
    std::unique_ptr<places::PlaceEdit> edit(const StopRequested& stop, FileError* error) override;

    FileError makeFolder(const QString& inside, const StopRequested& stop);
    FileError put(const QString& inside, const places::LocalCopy& content, const PlaceItem& item,
                  const StopRequested& stop);
    FileError putLink(const QString& inside, const PlaceItem& link, const StopRequested& stop);
    FileError remove(const QString& inside, const StopRequested& stop);
    FileError rename(const QString& from, const QString& to, bool mayReplace, const StopRequested& stop);
    FileError setModified(const QString& inside, qint64 modified, const StopRequested& stop);
    FileError setPermissions(const QString& inside, quint32 permissions, const StopRequested& stop);

private:
    class Lease;
    using Use = std::function<FileError(RemoteClient&)>;

    FileError with(const StopRequested& stop, const QString& inside, const Use& use);
    FileError makeFolderIn(RemoteClient& client, const QString& inside);
    FileError replace(RemoteClient& client, const QString& temporary, const QString& target);
    FileError located(FileError error, const QString& inside) const;

    struct Idle
    {
        std::unique_ptr<RemoteClient> client;
        std::chrono::steady_clock::time_point since;
    };

    const QString m_container;
    const int m_mostConnections;
    const Profile m_profile;
    const ClientMaker m_maker;
    std::mutex m_mutex;
    std::condition_variable m_changed;
    std::vector<Idle> m_idle;
    int m_open = 0;
    FileError m_lastFailure; // of connecting
    std::chrono::steady_clock::time_point m_failedAt;
};

} // namespace chrono_compare::remote
