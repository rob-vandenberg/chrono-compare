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

#include "remote/remote_place.h"

#include "places/places.h"
#include "places/staging.h"
#include "remote/remote_address.h"
#include "remote/remote_login.h"

#include <QCoreApplication>

#include <algorithm>
#include <chrono>

// --- Version ------------------------------------------------------------
// remote_place.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

using places::LocalCopy;
using places::PlaceAbilities;
using places::PlaceEdit;

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::chrono::milliseconds pollTime{100};
constexpr std::chrono::seconds doubtedAfter{20}; // an unused connection is looked at before it is used again
constexpr std::chrono::seconds failureHolds{3}; // not every folder of a tree waits for a server that is away

class RemoteEdit : public PlaceEdit
{
public:
    RemoteEdit(std::shared_ptr<RemotePlace> place, StopRequested stop)
        : m_place(std::move(place))
        , m_stop(std::move(stop))
    {
    }

    FileResult<PlaceItem> look(const QString& inside) const override { return m_place->look(inside, m_stop); }
    FileResult<std::vector<PlaceItem>> list(const QString& inside) const override
    {
        return m_place->list(inside, m_stop);
    }
    FileResult<LocalCopy> fetch(const QString& inside, const StopRequested& stop) override
    {
        return m_place->fetch(inside, stop, {});
    }
    FileError makeFolder(const QString& inside) override { return m_place->makeFolder(inside, m_stop); }
    FileError put(const QString& inside, const LocalCopy& content, const PlaceItem& item) override
    {
        return m_place->put(inside, content, item, m_stop);
    }
    FileError putLink(const QString& inside, const PlaceItem& link) override
    {
        return m_place->putLink(inside, link, m_stop);
    }
    FileError remove(const QString& inside) override { return m_place->remove(inside, m_stop); }
    FileError rename(const QString& from, const QString& to, bool mayReplace) override
    {
        return m_place->rename(from, to, mayReplace, m_stop);
    }
    FileError setModified(const QString& inside, qint64 modified) override
    {
        return m_place->setModified(inside, modified, m_stop);
    }
    FileError setPermissions(const QString& inside, quint32 permissions) override
    {
        return m_place->setPermissions(inside, permissions, m_stop);
    }
    FileError commit(const StopRequested&, const FileProgress&) override { return {}; }

private:
    std::shared_ptr<RemotePlace> m_place;
    StopRequested m_stop;
};

// What has to be done also after a cancel, such as removing what arrived of a file.
class WithoutStop
{
public:
    WithoutStop(RemoteClient& client, const StopRequested& stop) : m_client(client), m_stop(stop)
    {
        m_client.setStop({});
    }
    WithoutStop(const WithoutStop&) = delete;
    WithoutStop& operator=(const WithoutStop&) = delete;
    ~WithoutStop() { m_client.setStop(m_stop); }

private:
    RemoteClient& m_client;
    const StopRequested& m_stop;
};

} // namespace

// A connection in use; it goes back when it is done.
class RemotePlace::Lease
{
public:
    Lease(RemotePlace& place, const StopRequested& stop) : m_place(place) { take(stop); }
    Lease(const Lease&) = delete;
    Lease& operator=(const Lease&) = delete;
    ~Lease()
    {
        if (!m_counted) {
            return;
        }
        std::unique_ptr<RemoteClient> dropped;
        {
            const std::lock_guard lock(m_place.m_mutex);
            if (m_client && !m_client->isBroken()) {
                m_client->setStop({});
                m_place.m_idle.push_back({std::move(m_client), Clock::now()});
            } else {
                dropped = std::move(m_client);
                --m_place.m_open;
            }
        }
        m_place.m_changed.notify_one();
    }

    RemoteClient* client() const { return m_client.get(); }
    const FileError& error() const { return m_error; }

private:
    void take(const StopRequested& stop)
    {
        Clock::time_point since;
        {
            std::unique_lock lock(m_place.m_mutex);
            while (m_place.m_idle.empty() && m_place.m_open >= m_place.m_mostConnections) {
                if (shouldStop(stop)) {
                    m_error = cancelled();
                    return;
                }
                m_place.m_changed.wait_for(lock, pollTime);
            }
            m_counted = true;
            if (!m_place.m_idle.empty()) {
                m_client = std::move(m_place.m_idle.back().client);
                since = m_place.m_idle.back().since;
                m_place.m_idle.pop_back();
            } else {
                ++m_place.m_open;
                if (!m_place.m_lastFailure.ok() && Clock::now() - m_place.m_failedAt < failureHolds) {
                    m_error = m_place.m_lastFailure;
                    return;
                }
            }
        }
        if (m_client) {
            m_client->setStop(stop);
            if (Clock::now() - since < doubtedAfter || m_client->isAlive()) {
                return;
            }
            m_client.reset();
            if (shouldStop(stop)) {
                m_error = cancelled();
                return;
            }
        }
        m_client = m_place.m_maker();
        m_client->setStop(stop);
        m_error = m_client->connect();
        const std::lock_guard lock(m_place.m_mutex);
        m_place.m_lastFailure = isCancelled(m_error) ? FileError{} : m_error;
        m_place.m_failedAt = Clock::now();
        if (!m_error.ok()) {
            m_client.reset();
        }
    }

    RemotePlace& m_place;
    std::unique_ptr<RemoteClient> m_client;
    FileError m_error;
    bool m_counted = false;
};

RemotePlace::RemotePlace(QString container, int connections, const Profile& profile, ClientMaker maker)
    : m_container(std::move(container))
    , m_mostConnections(std::clamp(connections, 1, 10))
    , m_profile(profile)
    , m_maker(std::move(maker))
{
}

RemotePlace::~RemotePlace() = default;

// With the whole path, as the person knows it.
FileError RemotePlace::located(FileError error, const QString& inside) const
{
    if (!error.ok()) {
        error.path = absolutePath(m_container + (m_container.startsWith(QLatin1String("profile:"))
                                                     ? QLatin1String("?/")
                                                     : QLatin1String("/"))
                                  + inside);
    }
    return error;
}

FileError RemotePlace::with(const StopRequested& stop, const QString& inside, const Use& use)
{
    const Lease lease(*this, stop);
    if (!lease.client()) {
        return located(lease.error(), inside);
    }
    return located(use(*lease.client()), inside);
}

PlaceAbilities RemotePlace::abilities() const
{
    PlaceAbilities abilities;
    abilities.isWritable = m_profile.type != ServiceType::Subversion || m_profile.revision.isEmpty();
    abilities.whyNotWritable = abilities.isWritable ? QString() : RemoteText::cannotChange();
    abilities.changesAtOnce = true;
    return abilities;
}

FileResult<PlaceItem> RemotePlace::look(const QString& inside, const StopRequested& stop)
{
    FileResult<PlaceItem> result = FileError{};
    const FileError error = with(stop, inside, [&](RemoteClient& client) {
        result = client.look(inside, false);
        return result.error;
    });
    return error.ok() ? result : error;
}

FileResult<PlaceItem> RemotePlace::lookThrough(const QString& inside, const StopRequested& stop)
{
    FileResult<PlaceItem> result = FileError{};
    const FileError error = with(stop, inside, [&](RemoteClient& client) {
        result = client.look(inside, true);
        return result.error;
    });
    return error.ok() ? result : error;
}

FileResult<std::vector<PlaceItem>> RemotePlace::list(const QString& inside, const StopRequested& stop)
{
    FileResult<std::vector<PlaceItem>> result = FileError{};
    const FileError error = with(stop, inside, [&](RemoteClient& client) {
        result = client.list(inside);
        return result.error;
    });
    return error.ok() ? std::move(result) : error;
}

FileResult<LocalCopy> RemotePlace::fetch(const QString& inside, const StopRequested& stop,
                                         const FileProgress& progress)
{
    FileResult<LocalCopy> copy = places::makeStagedFile();
    if (!copy.ok()) {
        return copy.error;
    }
    const FileError error = with(stop, inside, [&](RemoteClient& client) -> FileError {
        const FileResult<PlaceItem> item = client.look(inside, true);
        if (!item.ok()) {
            return item.error;
        }
        if (item.value->isFolder()) {
            return makeFileError(FileErrorKind::IsAFolder, inside);
        }
        if (item.value->size > places::stagingRoom()) {
            return makeFileError(FileErrorKind::DiskFull, inside);
        }
        QFile file(copy.value->path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return remoteError(file.errorString());
        }
        if (FileError failure = client.download(inside, file, progress); !failure.ok()) {
            return failure;
        }
        if (!file.flush()) {
            return makeFileError(FileErrorKind::DiskFull, inside);
        }
        // Cut off without a word, or changed meanwhile.
        return client.keepsSize(inside) && file.size() != item.value->size ? remoteError(RemoteText::connectionLost())
                                                                           : FileError{};
    });
    return error.ok() ? copy : error;
}

std::unique_ptr<PlaceEdit> RemotePlace::edit(const StopRequested& stop, FileError* error)
{
    Q_UNUSED(error)
    return std::make_unique<RemoteEdit>(shared_from_this(), stop);
}

FileError RemotePlace::makeFolderIn(RemoteClient& client, const QString& inside)
{
    FileError error = client.makeFolder(inside);
    if (error.ok() || isCancelled(error)) {
        return error;
    }
    const FileResult<PlaceItem> there = client.look(inside, true);
    if (there.ok()) {
        return makeFileError(FileErrorKind::AlreadyExists, inside);
    }
    // The folder above it may be missing too.
    const qsizetype slash = inside.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0 || client.look(inside.first(slash), true).ok()) {
        return error;
    }
    if (FileError above = makeFolderIn(client, inside.first(slash)); !above.ok()) {
        return above;
    }
    return client.makeFolder(inside);
}

FileError RemotePlace::makeFolder(const QString& inside, const StopRequested& stop)
{
    return with(stop, inside, [&](RemoteClient& client) { return makeFolderIn(client, inside); });
}

FileError RemotePlace::put(const QString& inside, const LocalCopy& content, const PlaceItem& item,
                           const StopRequested& stop)
{
    return with(stop, inside, [&](RemoteClient& client) -> FileError {
        QString target = inside;
        FileResult<PlaceItem> old = client.look(target, false);
        // What a link leads to is written, not the link.
        for (int depth = 0; depth < 8 && old.ok() && old.value->type == ItemType::Link
             && !old.value->linkTarget.isEmpty();
             ++depth) {
            const QString leadsTo = QString::fromUtf8(old.value->linkTarget);
            const qsizetype slash = target.lastIndexOf(QLatin1Char('/'));
            target = leadsTo.startsWith(QLatin1Char('/')) || slash < 0 ? leadsTo : target.first(slash + 1) + leadsTo;
            old = client.look(target, false);
        }
        if (!old.ok() && old.error.kind != FileErrorKind::NotFound) {
            return old.error;
        }
        if (old.ok() && old.value->isFolder()) {
            return makeFileError(FileErrorKind::IsAFolder, inside);
        }
        PlaceItem wanted = item;
        if (!m_profile.copiesTimes) {
            wanted.modified = 0;
        }
        // Those of a file that is replaced stay as they are.
        if (!m_profile.copiesPermissions) {
            wanted.permissions = old.ok() ? old.value->permissions : 0;
        }
        const ClientAbilities abilities = client.abilities();
        if (abilities.uploadsWhole) {
            FileError error = client.upload(target, content.path, wanted, places::JobScope::progress());
            if (error.ok() && abilities.setsTimes && wanted.modified > 0) {
                client.setModified(target, wanted.modified);
            }
            return error;
        }
        const QString temporary = temporaryNameBeside(target);
        FileError error = client.upload(temporary, content.path, wanted, places::JobScope::progress());
        if (error.ok()) {
            // As far as the server can: the file is whole without them.
            if (abilities.setsPermissions && wanted.permissions != 0) {
                client.setPermissions(temporary, wanted.permissions & 0777);
            }
            if (abilities.setsTimes && wanted.modified > 0) {
                client.setModified(temporary, wanted.modified);
            }
            error = shouldStop(stop) ? cancelled() : FileError{};
        }
        if (!error.ok()) {
            const WithoutStop withoutStop(client, stop);
            client.removeFile(temporary);
            return error;
        }
        // From here to its end it is one step; a cancel comes too late.
        const WithoutStop withoutStop(client, stop);
        return replace(client, temporary, target);
    });
}

// Gives what arrived whole its name. Where the server does not let one file take the place of another, the old one
// waits under a name of its own until the new one has its name.
FileError RemotePlace::replace(RemoteClient& client, const QString& temporary, const QString& target)
{
    const FileError first = client.rename(temporary, target, true);
    if (first.ok()) {
        return {};
    }
    const FileResult<PlaceItem> arrived = client.look(temporary, false);
    if (!arrived.ok()) {
        // It has its name after all, or nothing can be said; what arrived is never removed here.
        const FileResult<PlaceItem> there = client.look(target, false);
        return there.ok() && arrived.error.kind == FileErrorKind::NotFound ? FileError{} : first;
    }
    const FileResult<PlaceItem> old = client.look(target, false);
    if (!old.ok()) {
        if (old.error.kind == FileErrorKind::NotFound && client.rename(temporary, target, false).ok()) {
            return {};
        }
        // The old one may be gone: the new one, which is whole, stays.
        return remoteError(RemoteText::keptUnder(lastPartOf(temporary)));
    }
    const QString aside = temporaryNameBeside(target);
    if (FileError error = client.rename(target, aside, false); !error.ok()) {
        client.removeFile(temporary);
        return error;
    }
    if (const FileError error = client.rename(temporary, target, false); !error.ok()) {
        if (!client.rename(aside, target, false).ok()) {
            return remoteError(RemoteText::keptUnder(lastPartOf(aside)));
        }
        client.removeFile(temporary);
        return error;
    }
    client.removeFile(aside);
    return {};
}

FileError RemotePlace::putLink(const QString& inside, const PlaceItem& link, const StopRequested& stop)
{
    return with(stop, inside, [&](RemoteClient& client) -> FileError {
        if (!client.abilities().makesLinks) {
            return remoteError(RemoteText::cannotMakeLinks());
        }
        const FileResult<PlaceItem> old = client.look(inside, false);
        if (!old.ok()) {
            return old.error.kind == FileErrorKind::NotFound ? client.makeLink(inside, link.linkTarget) : old.error;
        }
        if (old.value->isFolder()) {
            return makeFileError(FileErrorKind::IsAFolder, inside);
        }
        const QString temporary = temporaryNameBeside(inside);
        if (FileError error = client.makeLink(temporary, link.linkTarget); !error.ok()) {
            return error;
        }
        const WithoutStop withoutStop(client, stop);
        return replace(client, temporary, inside);
    });
}

FileError RemotePlace::remove(const QString& inside, const StopRequested& stop)
{
    return with(stop, inside, [&](RemoteClient& client) -> FileError {
        const FileResult<PlaceItem> item = client.look(inside, false);
        if (!item.ok()) {
            return item.error;
        }
        if (!item.value->isFolder()) {
            return client.removeFile(inside);
        }
        FileError error = client.removeFolder(inside);
        // Servers say it in their own words.
        if (!error.ok() && !isCancelled(error)) {
            const FileResult<std::vector<PlaceItem>> items = client.list(inside);
            if (items.ok() && !items.value->empty()) {
                return makeFileError(FileErrorKind::FolderNotEmpty, inside);
            }
        }
        return error;
    });
}

namespace {

// Whether the folder lists an item of exactly this name. When it cannot be listed, it may.
bool isInFolder(RemoteClient& client, const QString& path)
{
    const FileResult<std::vector<PlaceItem>> items = client.list(path.left(path.lastIndexOf(QLatin1Char('/'))));
    return !items.ok() || std::ranges::any_of(*items.value, [name = lastPartOf(path)](const PlaceItem& item) {
        return item.name == name;
    });
}

} // namespace

FileError RemotePlace::rename(const QString& from, const QString& to, bool mayReplace, const StopRequested& stop)
{
    return with(stop, to, [&](RemoteClient& client) -> FileError {
        const FileResult<PlaceItem> old = client.look(to, false);
        if (!old.ok()) {
            return old.error.kind == FileErrorKind::NotFound ? client.rename(from, to, false) : old.error;
        }
        // Another way to write the same name, where the server takes no notice of capitals; elsewhere it is another file.
        if (from.compare(to, Qt::CaseInsensitive) == 0 && from != to && !isInFolder(client, to)) {
            return client.rename(from, to, false);
        }
        if (!mayReplace) {
            return makeFileError(FileErrorKind::AlreadyExists, to);
        }
        if (old.value->isFolder()) {
            return remoteError(RemoteText::cannotRenameFolder());
        }
        const FileError first = client.rename(from, to, true);
        if (first.ok() || isCancelled(first)) {
            return first;
        }
        const WithoutStop withoutStop(client, stop);
        if (!client.look(from, false).ok() || !client.look(to, false).ok()) {
            return first;
        }
        const QString aside = temporaryNameBeside(to);
        if (!client.rename(to, aside, false).ok()) {
            return first;
        }
        if (const FileError error = client.rename(from, to, false); !error.ok()) {
            return client.rename(aside, to, false).ok() ? error
                                                        : remoteError(RemoteText::keptUnder(lastPartOf(aside)));
        }
        client.removeFile(aside);
        return {};
    });
}

FileError RemotePlace::setModified(const QString& inside, qint64 modified, const StopRequested& stop)
{
    return with(stop, inside, [&](RemoteClient& client) { return client.setModified(inside, modified); });
}

FileError RemotePlace::setPermissions(const QString& inside, quint32 permissions, const StopRequested& stop)
{
    return with(stop, inside, [&](RemoteClient& client) { return client.setPermissions(inside, permissions); });
}

} // namespace chrono_compare::remote
