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


#include "places/places.h"

#include "places/archive_edit.h"
#include "places/archive_place.h"
#include "places/archive_types.h"
#include "places/snapshot_format.h"
#include "places/staging.h"
#include "remote/remote_address.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <list>
#include <mutex>
#include <utility>

#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// places.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services, also by profile, and their archives
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr std::size_t mostKept = 12; // opened places
constexpr int deepestNesting = 6; // an archive in an archive in an archive
thread_local PlaceWork* currentWork = nullptr;
thread_local const JobScope* currentJob = nullptr;

class PlacesText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::places::Places)

public:
    static QString cannotMake() { return tr("Archives of this kind cannot be made."); }
    static QString tooDeep() { return tr("The archives are packed too deep into each other."); }
};

struct Opened
{
    QString container;
    QString version; // what it was when it was opened
    std::shared_ptr<Place> place;
};

struct Cache
{
    std::mutex mutex;
    std::list<Opened> opened; // the last used first
};

Cache& cache()
{
    static Cache places;
    return places;
}

struct Schemes
{
    std::mutex mutex;
    QHash<QString, PlaceOpener> openers;
    std::atomic<bool> any = false;
};

Schemes& schemes()
{
    static Schemes all;
    return all;
}

PlaceOpener openerOf(const QString& path)
{
    Schemes& all = schemes();
    if (!all.any || path.startsWith(QLatin1Char('/'))) {
        return {};
    }
    const std::optional<remote::RemotePath> remote = remote::splitRemotePath(path);
    if (!remote) {
        return {};
    }
    const std::lock_guard lock(all.mutex);
    return all.openers.value(remote->scheme);
}

// Whether a container is a service itself, not an archive that lies there.
bool isService(const QString& container)
{
    const std::optional<remote::RemotePath> remote = remote::splitRemotePath(container);
    return remote && remote->inside.isEmpty() && openerOf(container);
}

StopRequested orOfJob(const StopRequested& stop)
{
    return stop ? stop : JobScope::stop();
}

// A path inside a container, as it is written in whole.
QString wholePath(const PlacePath& path)
{
    const bool isProfile = path.container.startsWith(QLatin1String("profile:")) && isService(path.container);
    return path.container + (isProfile ? QLatin1String("?/") : QLatin1String("/")) + path.inside;
}

QString nameOf(const QString& path)
{
    return path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
}

bool isRegularFile(const QString& path, bool& isFolder)
{
    struct stat status;
    const bool exists = ::stat(QFile::encodeName(path).constData(), &status) == 0;
    isFolder = exists && S_ISDIR(status.st_mode);
    return exists && S_ISREG(status.st_mode);
}

// The archive on the disk that a path leads into.
std::optional<PlacePath> findOnDisk(const QString& path, bool asFolder)
{
    if (!path.startsWith(QLatin1Char('/'))) {
        return std::nullopt;
    }
    for (qsizetype end = path.size(); end > 0; end = path.lastIndexOf(QLatin1Char('/'), end - 1)) {
        const QString prefix = path.first(end);
        bool isFolder = false;
        if (end == path.size() && !asFolder) {
            continue;
        }
        if (isRegularFile(prefix, isFolder)) {
            return isArchiveName(nameOf(prefix)) ? std::optional(PlacePath{prefix, path.mid(end + 1)}) : std::nullopt;
        }
        if (isFolder) {
            break;
        }
    }
    return std::nullopt;
}

int nesting(const QString& container)
{
    int depth = 0;
    for (const QString& part : container.split(QLatin1Char('/'))) {
        depth += isArchiveName(part) ? 1 : 0;
    }
    return depth;
}

// On into an archive inside the place, when the way leads through one.
PlacePath descended(PlacePath path, bool asFolder, const StopRequested& stop)
{
    for (int depth = 0; depth < deepestNesting && !path.inside.isEmpty();) {
        const FileResult<std::shared_ptr<Place>> place = open(path.container, stop);
        if (!place.ok() || !(*place.value)->abilities().hasContents) {
            return path;
        }
        bool went = false;
        for (qsizetype end = path.inside.indexOf(QLatin1Char('/'));;
             end = path.inside.indexOf(QLatin1Char('/'), end + 1)) {
            const bool isWhole = end < 0;
            const QString prefix = isWhole ? path.inside : path.inside.first(end);
            if (isWhole && !asFolder) {
                return path;
            }
            if (!isArchiveName(nameOf(prefix))) {
                if (isWhole) {
                    return path;
                }
                continue;
            }
            const PlaceEdit* edit = currentWork ? currentWork->startedEdit(path.container) : nullptr;
            const FileResult<PlaceItem> item = edit ? edit->look(prefix) : (*place.value)->look(prefix, stop);
            if (!item.ok()) {
                return path;
            }
            if (item.value->type == ItemType::File && isArchiveName(nameOf(prefix))) {
                path = {wholePath({path.container, prefix}), isWhole ? QString() : path.inside.mid(end + 1)};
                went = true;
                ++depth;
                break;
            }
            if (isWhole) {
                return path;
            }
        }
        if (!went) {
            return path;
        }
    }
    return path;
}

FileResult<std::shared_ptr<Place>> openArchive(const QString& container, const LocalCopy& file,
                                               const StopRequested& stop)
{
    const std::shared_ptr<const ArchiveTypes> types = ArchiveTypes::current();
    const ArchiveType* type = types->typeOf(nameOf(container));
    QFile begin(file.path);
    if (begin.open(QIODevice::ReadOnly | QIODevice::Unbuffered) && begin.read(4) == "CCSS") {
        return SnapshotPlace::make(file.path, stop);
    }
    return std::shared_ptr<Place>(std::make_shared<ArchivePlace>(container, file, type ? type->id : QString(),
                                                                 type && type->holdsOneFile));
}

// What tells one version of a container from the next, and how to open it.
struct ContainerVersion
{
    QString version;
    PlacePath outer; // of an archive inside another
    std::shared_ptr<Place> outerPlace;
    FileError error;
};

ContainerVersion versionOf(const QString& container, const StopRequested& stop)
{
    ContainerVersion result;
    struct stat status;
    if (::stat(QFile::encodeName(container).constData(), &status) == 0) {
        result.version = QStringLiteral("%1:%2:%3:%4:%5")
                             .arg(status.st_size)
                             .arg(status.st_mtim.tv_sec)
                             .arg(status.st_mtim.tv_nsec)
                             .arg(status.st_ino)
                             .arg(status.st_ctim.tv_nsec);
        return result;
    }
    const int failure = errno;
    const bool isRemote = bool(openerOf(container));
    const std::optional<PlacePath> outer
        = failure == ENOTDIR || isRemote ? find(container, false, stop) : std::nullopt;
    if (!outer) {
        result.error = makeSystemFileError(failure, container);
        return result;
    }
    const FileResult<std::shared_ptr<Place>> place = open(outer->container, stop);
    if (!place.ok()) {
        result.error = place.error;
        return result;
    }
    result.outer = *outer;
    result.outerPlace = *place.value;
    result.version = QStringLiteral("in %1").arg(quintptr(place.value->get()));
    if (isRemote) {
        // The place stays, and what lies in it may change.
        const FileResult<PlaceItem> item = (*place.value)->look(outer->inside, stop);
        if (!item.ok()) {
            result.error = item.error;
            return result;
        }
        result.version += QStringLiteral(":%1:%2").arg(item.value->size).arg(item.value->modified);
    }
    return result;
}

} // namespace

bool mayBeInPlace(int systemError, const QString& path)
{
    return systemError == ENOTDIR || currentWork || (schemes().any && openerOf(path));
}

std::optional<PlacePath> find(const QString& path, bool asFolder, const StopRequested& givenStop)
{
    const StopRequested stop = orOfJob(givenStop);
    std::optional<PlacePath> found;
    if (openerOf(path)) {
        const std::optional<remote::RemotePath> remote = remote::splitRemotePath(path);
        found = PlacePath{remote->container, remote->inside};
        while (found->inside.size() > 1 && found->inside.endsWith(QLatin1Char('/'))) {
            found->inside.chop(1);
        }
        return descended(*found, asFolder, stop);
    }
    if (currentWork) {
        found = currentWork->findNew(path, asFolder);
    }
    if (!found) {
        found = findOnDisk(path, asFolder);
    }
    if (!found) {
        return std::nullopt;
    }
    while (found->inside.endsWith(QLatin1Char('/'))) {
        found->inside.chop(1);
    }
    return descended(*found, asFolder, stop);
}

FileResult<std::shared_ptr<Place>> open(const QString& container, const StopRequested& stop)
{
    Cache& all = cache();
    if (isService(container)) {
        return openerOf(container)(container, orOfJob(stop));
    }
    if (nesting(container) > deepestNesting) {
        return placeError(container, PlacesText::tooDeep());
    }
    const ContainerVersion version = versionOf(container, stop);
    if (!version.error.ok()) {
        return version.error;
    }
    {
        const std::lock_guard lock(all.mutex);
        for (auto it = all.opened.begin(); it != all.opened.end(); ++it) {
            if (it->container == container && it->version == version.version) {
                all.opened.splice(all.opened.begin(), all.opened, it);
                return it->place;
            }
        }
    }
    LocalCopy file{container, nullptr};
    if (version.outerPlace) {
        FileResult<LocalCopy> copy = version.outerPlace->fetch(version.outer.inside, stop, {});
        if (!copy.ok()) {
            return copy.error;
        }
        file = *copy.value;
    }
    FileResult<std::shared_ptr<Place>> place = openArchive(container, file, stop);
    if (!place.ok()) {
        return place.error;
    }
    std::list<Opened> dropped; // unpacked files are removed outside the lock
    const std::lock_guard lock(all.mutex);
    for (auto it = all.opened.begin(); it != all.opened.end();) {
        const auto next = std::next(it);
        if (it->container == container) {
            // Another thread may have been quicker.
            if (it->version == version.version) {
                return it->place;
            }
            dropped.splice(dropped.end(), all.opened, it);
        }
        it = next;
    }
    all.opened.push_front({container, version.version, *place.value});
    while (all.opened.size() > mostKept) {
        dropped.splice(dropped.end(), all.opened, std::prev(all.opened.end()));
    }
    return place;
}

PlaceAbilities abilitiesOf(const QString& path, bool asFolder, const StopRequested& stop)
{
    const std::optional<PlacePath> found = find(path, asFolder, stop);
    if (!found) {
        return {};
    }
    const FileResult<std::shared_ptr<Place>> place = open(found->container, stop);
    if (!place.ok() || !(*place.value)->look({}, stop).ok()) {
        return {};
    }
    return (*place.value)->abilities();
}

FileResult<PlaceItem> look(const PlacePath& path, const StopRequested& stop, bool followLinks)
{
    const auto withPath = [&path](FileResult<PlaceItem> result) {
        if (!result.ok() && (result.error.path.isEmpty() || result.error.path == path.inside)) {
            result.error.path = wholePath(path);
        }
        return result;
    };
    if (const PlaceEdit* edit = currentWork ? currentWork->startedEdit(path.container) : nullptr) {
        return withPath(edit->look(path.inside));
    }
    const FileResult<std::shared_ptr<Place>> place = open(path.container, stop);
    if (!place.ok()) {
        return place.error;
    }
    return withPath(followLinks ? (*place.value)->lookThrough(path.inside, orOfJob(stop))
                                : (*place.value)->look(path.inside, orOfJob(stop)));
}

FileResult<std::vector<PlaceItem>> list(const PlacePath& path, const StopRequested& stop)
{
    if (const PlaceEdit* edit = currentWork ? currentWork->startedEdit(path.container) : nullptr) {
        return edit->list(path.inside);
    }
    const FileResult<std::shared_ptr<Place>> place = open(path.container, stop);
    return place.ok() ? (*place.value)->list(path.inside, orOfJob(stop)) : FileResult<std::vector<PlaceItem>>(place.error);
}

FileResult<LocalCopy> fetch(const PlacePath& path, const StopRequested& stop, const FileProgress& progress)
{
    if (PlaceEdit* edit = currentWork ? currentWork->startedEdit(path.container) : nullptr) {
        return edit->fetch(path.inside, orOfJob(stop));
    }
    const FileResult<std::shared_ptr<Place>> place = open(path.container, stop);
    if (!place.ok()) {
        return place.error;
    }
    FileResult<LocalCopy> copy = (*place.value)->fetch(path.inside, orOfJob(stop), progress);
    if (!copy.ok() && copy.error.path == path.inside) {
        copy.error.path = wholePath(path);
    }
    return copy;
}

std::unique_ptr<QIODevice> openFile(const PlacePath& path, const StopRequested& stop, FileError* error)
{
    const FileResult<std::shared_ptr<Place>> place = open(path.container, stop);
    if (!place.ok()) {
        *error = place.error;
        return nullptr;
    }
    return (*place.value)->open(path.inside, orOfJob(stop), error);
}

FileResult<LocalCopy> namedCopy(const QString& path, const StopRequested& stop)
{
    struct stat status;
    const bool exists = ::stat(QFile::encodeName(path).constData(), &status) == 0;
    const std::optional<PlacePath> inPlace
        = !exists && mayBeInPlace(errno, path) ? find(path, false, stop) : std::nullopt;
    if (!inPlace) {
        return LocalCopy{path, nullptr};
    }
    const FileResult<LocalCopy> copy = fetch(*inPlace, stop);
    if (!copy.ok()) {
        return copy.error;
    }
    const std::shared_ptr<QTemporaryDir> folder = makeStagingFolder();
    const QString named = folder->filePath(nameOf(path));
    if (!folder->isValid()) {
        return placeError(path, folder->errorString());
    }
    QFile content(copy.value->path);
    if (!content.copy(named)) {
        return placeError(path, content.errorString());
    }
    return LocalCopy{named, folder};
}

JobScope::JobScope(StopRequested stop, FileProgress progress)
    : m_stop(std::move(stop))
    , m_progress(std::move(progress))
    , m_outer(std::exchange(currentJob, this))
{
}

JobScope::~JobScope()
{
    currentJob = m_outer;
}

StopRequested JobScope::stop()
{
    return currentJob ? currentJob->m_stop : StopRequested();
}

FileProgress JobScope::progress()
{
    return currentJob ? currentJob->m_progress : FileProgress();
}

bool changesAtOnce(const PlacePath& path)
{
    const FileResult<std::shared_ptr<Place>> place = open(path.container);
    return place.ok() && (*place.value)->abilities().changesAtOnce;
}

FileError change(const PlacePath& path, const std::function<FileError(PlaceEdit&)>& change,
                 const StopRequested& givenStop)
{
    const StopRequested stop = orOfJob(givenStop);
    if (isService(path.container)) {
        // Nothing has to wait for the rest of the work.
        const FileResult<std::shared_ptr<Place>> place = open(path.container, stop);
        if (!place.ok()) {
            return place.error;
        }
        FileError error;
        if (const PlaceAbilities abilities = (*place.value)->abilities(); !abilities.isWritable) {
            return placeError(wholePath(path), abilities.whyNotWritable);
        }
        const std::unique_ptr<PlaceEdit> edit = (*place.value)->edit(stop, &error);
        return edit ? change(*edit) : error;
    }
    std::optional<PlaceWork> own;
    if (!currentWork) {
        own.emplace();
    }
    PlaceWork& work = *currentWork;
    FileError error;
    PlaceEdit* edit = work.edit(path.container, stop, &error);
    if (!edit) {
        return error;
    }
    if (error = change(*edit); !error.ok()) {
        return error;
    }
    while (own && !work.next().isEmpty()) {
        if (error = work.commit(work.next(), stop, {}); !error.ok()) {
            return error;
        }
    }
    return {};
}

PlaceWork::PlaceWork() : m_outer(std::exchange(currentWork, this))
{
}

PlaceWork::~PlaceWork()
{
    currentWork = m_outer;
}

PlaceWork* PlaceWork::current()
{
    return currentWork;
}

PlaceEdit* PlaceWork::startedEdit(const QString& container) const
{
    const auto found = m_open.find(container);
    return found == m_open.end() ? nullptr : found->second.edit.get();
}

PlaceEdit* PlaceWork::edit(const QString& container, const StopRequested& stop, FileError* error)
{
    if (PlaceEdit* started = startedEdit(container)) {
        return started;
    }
    const FileResult<std::shared_ptr<Place>> place = open(container, stop);
    if (!place.ok()) {
        *error = place.error;
        return nullptr;
    }
    // A changed archive inside another has to go back into that one.
    if (const std::optional<PlacePath> outer = isService(container) ? std::nullopt : find(container, false, stop)) {
        const FileResult<std::shared_ptr<Place>> around = open(outer->container, stop);
        if (!around.ok() || !(*around.value)->abilities().isWritable) {
            *error = around.ok() ? placeError(outer->container, (*around.value)->abilities().whyNotWritable)
                                 : around.error;
            return nullptr;
        }
    }
    Open opened;
    opened.place = *place.value;
    opened.edit = opened.place->edit(stop, error);
    if (!opened.edit) {
        return nullptr;
    }
    return m_open.emplace(container, std::move(opened)).first->second.edit.get();
}

FileError PlaceWork::makeArchive(const QString& path)
{
    const std::shared_ptr<const ArchiveTypes> types = ArchiveTypes::current();
    const ArchiveType* type = types->typeOf(nameOf(path));
    std::unique_ptr<PlaceEdit> edit = type ? ArchiveEdit::ofNew(path, type->id) : nullptr;
    if (!edit) {
        return placeError(path, PlacesText::cannotMake());
    }
    Open opened;
    opened.edit = std::move(edit);
    opened.isNew = true;
    m_open.insert_or_assign(path, std::move(opened));
    return {};
}

const std::optional<PlacePath> PlaceWork::findNew(const QString& path, bool asFolder) const
{
    for (const auto& [container, opened] : m_open) {
        if (!opened.isNew) {
            continue;
        }
        if (path == container && asFolder) {
            return PlacePath{container, {}};
        }
        if (path.startsWith(container + QLatin1Char('/'))) {
            return PlacePath{container, path.mid(container.size() + 1)};
        }
    }
    return std::nullopt;
}

void PlaceWork::afterCommit(const QString& container, std::function<FileError()> action)
{
    m_open[container].after.push_back(std::move(action));
}

QString PlaceWork::next() const
{
    QString longest;
    for (const auto& [container, opened] : m_open) {
        if (container.size() > longest.size()) {
            longest = container;
        }
    }
    return longest;
}

FileError PlaceWork::commit(const QString& container, const StopRequested& stop, const FileProgress& progress)
{
    const auto found = m_open.find(container);
    if (found == m_open.end()) {
        return {};
    }
    if (found->second.edit) {
        if (FileError error = found->second.edit->commit(stop, progress); !error.ok()) {
            return error;
        }
    }
    // From here on the container is as it has to be; what comes now may change it again.
    const Open done = std::move(found->second);
    m_open.erase(found);
    FileError first;
    for (const std::function<FileError()>& action : done.after) {
        if (FileError error = action(); !error.ok() && first.ok()) {
            first = error;
        }
    }
    return first;
}

void PlaceWork::drop(const QString& container)
{
    m_open.erase(container);
}

void registerScheme(const QString& scheme, PlaceOpener opener)
{
    Schemes& all = schemes();
    const std::lock_guard lock(all.mutex);
    all.openers.insert(scheme.toLower(), std::move(opener));
    all.any = true;
}

void closeAll()
{
    std::list<Opened> dropped;
    const std::lock_guard lock(cache().mutex);
    dropped.swap(cache().opened);
}

} // namespace chrono_compare::places
