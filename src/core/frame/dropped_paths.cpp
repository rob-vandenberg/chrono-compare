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

#include "frame/dropped_paths.h"

#include "places/archive_types.h"
#include "places/places.h"
#include "places/snapshot_format.h"
#include "remote/remote_address.h"

#include <QFileInfo>

// --- Version ------------------------------------------------------------
// dropped_paths.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives as folders, snapshots with their folder
// v0.0.5: Initial release

namespace chrono_compare {

SessionRecord sessionForPaths(QStringList paths, const FileSessionTypeChooser& chooseFileType)
{
    SessionRecord record;
    QList<bool> isFolder;
    qsizetype folders = 0;
    for (const QString& path : paths) {
        if (remote::isRemotePath(path)) {
            const std::optional<places::PlacePath> place = places::find(path, true);
            const FileResult<places::PlaceItem> item
                = place ? places::look(*place, {}, true) : FileResult<places::PlaceItem>(FileError{});
            isFolder.append(item.ok() ? item.value->isFolder() : path == remote::parentOf(path));
            folders += isFolder.last() ? 1 : 0;
            continue;
        }
        const QFileInfo info(path);
        isFolder.append(info.isDir() || (info.isFile() && places::isArchiveName(info.fileName())));
        folders += isFolder.last() ? 1 : 0;
    }
    // A snapshot alone is compared with the folder it was made of.
    if (paths.size() == 1 && paths.first().endsWith(places::snapshotExtension(), Qt::CaseInsensitive)) {
        if (const FileResult<places::SnapshotHeader> header = places::readSnapshotHeader(paths.first()); header.ok()) {
            record.type = SessionType::FolderCompare;
            record.paths = {paths.first(), header.value->folder};
            return record;
        }
    }
    if (folders == paths.size()) {
        record.type = paths.size() >= 3 ? SessionType::FolderMerge : SessionType::FolderCompare;
        record.paths = paths;
        return record;
    }
    if (paths.size() == 2 && folders == 1) {
        const qsizetype folder = isFolder.at(0) ? 0 : 1;
        paths[folder] += QLatin1Char('/') + QFileInfo(paths.at(1 - folder)).fileName();
    }
    record.paths = paths;
    const QString ending = QFileInfo(paths.first()).suffix().toLower();
    if (paths.size() == 1 && (ending == QLatin1String("diff") || ending == QLatin1String("patch"))) {
        record.type = SessionType::TextPatch;
    } else if (paths.size() >= 3) {
        record.type = SessionType::TextMerge;
    } else {
        record.type = chooseFileType ? chooseFileType(paths) : SessionType::TextCompare;
    }
    return record;
}

} // namespace chrono_compare
