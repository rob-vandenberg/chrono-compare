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

#include <map>

// --- Version ------------------------------------------------------------
// places.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services, also by profile, and their archives
// v0.2.31: Initial release

// The way from a path of the person to what lies there: into an archive or a snapshot (/home/me/photos.zip/a.jpg), also
// one inside another, and later to a remote service (scheme://server/folder).
//
// The code for files on a disk asks the disk first, and turns to this only when the disk says that the way leads
// through something that is no folder (ENOTDIR); so what lies on a disk costs nothing more.
namespace chrono_compare::places {

struct PlacePath
{
    QString container; // the archive, which may itself lie in another
    QString inside;
};

// Where a path leads into; nothing: it is a path on a disk. asFolder: an archive itself counts too, as its root.
std::optional<PlacePath> find(const QString& path, bool asFolder = false, const StopRequested& stop = {});

// Whether the disk's answer (an errno) may mean that the path leads into a place.
bool mayBeInPlace(int systemError, const QString& path);

// The place at a container; opened once, as long as it does not change.
FileResult<std::shared_ptr<Place>> open(const QString& container, const StopRequested& stop = {});
PlaceAbilities abilitiesOf(const QString& path, bool asFolder, const StopRequested& stop = {});

// Of a path in a place; with the changes of the work that is going on in this thread.
FileResult<PlaceItem> look(const PlacePath& path, const StopRequested& stop = {}, bool followLinks = false);
FileResult<std::vector<PlaceItem>> list(const PlacePath& path, const StopRequested& stop = {});
FileResult<LocalCopy> fetch(const PlacePath& path, const StopRequested& stop = {}, const FileProgress& progress = {});
std::unique_ptr<QIODevice> openFile(const PlacePath& path, const StopRequested& stop, FileError* error);

// A file for another program, which needs its name too: the file itself, or a copy of what lies in a place.
FileResult<LocalCopy> namedCopy(const QString& path, const StopRequested& stop);

// Changes a place: what is done in change() is done at once when there is no work in this thread; otherwise it is part
// of the work.
FileError change(const PlacePath& path, const std::function<FileError(PlaceEdit&)>& change,
                 const StopRequested& stop = {});

// What the work of this thread wants to be told and asked, where the way to a place has no room for it: whether to end
// early, and how far a file is. It holds until it goes; one within another takes its place meanwhile.
class JobScope
{
public:
    explicit JobScope(StopRequested stop, FileProgress progress = {});
    ~JobScope();
    JobScope(const JobScope&) = delete;
    JobScope& operator=(const JobScope&) = delete;

    static StopRequested stop(); // of the work that is going on in this thread
    static FileProgress progress();

private:
    StopRequested m_stop;
    FileProgress m_progress;
    const JobScope* m_outer;
};

// Whether a path leads into a place whose changes happen at once, so that there is nothing to wait for.
bool changesAtOnce(const PlacePath& path);

// All changes of one job, so that an archive is made anew once, not for each of its files. It holds for the thread it
// was made in, until it goes; what was not committed then is dropped, and the places stay as they were.
class PlaceWork
{
public:
    PlaceWork();
    ~PlaceWork();
    PlaceWork(const PlaceWork&) = delete;
    PlaceWork& operator=(const PlaceWork&) = delete;

    static PlaceWork* current();

    PlaceEdit* edit(const QString& container, const StopRequested& stop, FileError* error);
    PlaceEdit* startedEdit(const QString& container) const;
    // An archive that is not there yet; its name says of which kind.
    FileError makeArchive(const QString& path);
    const std::optional<PlacePath> findNew(const QString& path, bool asFolder) const;

    // What has to wait until the changes of a container are safe, such as removing what was moved into it.
    void afterCommit(const QString& container, std::function<FileError()> action);

    // The container whose changes are next to be made; empty when there are none. An archive inside another comes
    // before that one.
    QString next() const;
    FileError commit(const QString& container, const StopRequested& stop, const FileProgress& progress);
    void drop(const QString& container);

private:
    struct Open
    {
        std::shared_ptr<Place> place;
        std::unique_ptr<PlaceEdit> edit;
        std::vector<std::function<FileError()>> after;
        bool isNew = false;
    };

    std::map<QString, Open> m_open;
    PlaceWork* m_outer;
};

// Remote services: the paths remote/remote_address.h describes are theirs. The opener gives the place of a container.
using PlaceOpener = std::function<FileResult<std::shared_ptr<Place>>(const QString& container, const StopRequested&)>;
void registerScheme(const QString& scheme, PlaceOpener opener);

// Forgets all opened places and their unpacked files, before the program ends.
void closeAll();

} // namespace chrono_compare::places
