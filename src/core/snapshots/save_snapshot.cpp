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


#include "snapshots/save_snapshot.h"

#include "files/atomic_file_writer.h"
#include "folders/content_tests.h"
#include "folders/local_folder_source.h"
#include "folders/name_filter.h"
#include "folders/other_filters.h"
#include "places/archive_types.h"
#include "places/snapshot_format.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>

#include <algorithm>
#include <memory>
#include <vector>

#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// save_snapshot.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare {

using namespace folders;
using places::SnapshotKind;

namespace {

constexpr qsizetype mostProblems = 1000;
constexpr int deepest = 2000; // below the longest path there can be

class SaveText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::SaveSnapshot)

public:
    static QString problem(const QString& path, const QString& reason) { return tr("%1: %2").arg(path, reason); }
    static QString loop() { return tr("The symbolic link leads back to a folder it lies in"); }
};

places::PlaceItem itemOf(const FolderEntry& entry)
{
    places::PlaceItem item;
    item.name = entry.name;
    item.size = entry.size;
    item.modified = entry.modified;
    item.permissions = entry.mode & 07777;
    item.owner = entry.owner;
    item.group = entry.group;
    item.linkTarget = entry.linkTarget;
    item.crc = entry.crc;
    return item;
}

SnapshotKind kindOf(EntryType type)
{
    switch (type) {
    case EntryType::File:
        return SnapshotKind::File;
    case EntryType::Folder:
        return SnapshotKind::Folder;
    case EntryType::SymbolicLink:
        return SnapshotKind::Link;
    default:
        return SnapshotKind::Other;
    }
}

class Saver
{
public:
    Saver(const SnapshotRequest& request, const JobToken& token, places::SnapshotWriter& writer, QString unfinished,
          SnapshotResult& result, const std::function<void(qint64, const QString&)>& progress)
        : m_request(request)
        , m_token(token)
        , m_writer(writer)
        , m_unfinished(std::move(unfinished))
        , m_result(result)
        , m_progress(progress)
        , m_source(std::make_shared<LocalFolderSource>(request.folder))
    {
        if (request.filters) {
            m_names.emplace(request.filters->nameFilter);
            m_others.emplace(request.filters->otherFilters, QDateTime::currentDateTime());
        }
    }

    // False when the base folder itself cannot be read, or the job was stopped.
    bool run()
    {
        std::vector<FolderIdentity> ancestors;
        return folder({}, FilterState::Included, ancestors, 0) && m_result.error.ok();
    }

private:
    // Folders that nothing is written of yet.
    struct Pending
    {
        places::PlaceItem item;
    };

    void write(SnapshotKind kind, const places::PlaceItem& item)
    {
        for (const Pending& folder : m_pending) {
            m_writer.add(SnapshotKind::Folder, folder.item);
            ++m_result.items;
        }
        m_pending.clear();
        m_writer.add(kind, item);
        ++m_result.items;
    }

    void problem(const QByteArray& path, const QString& reason)
    {
        if (m_result.problems.size() < mostProblems) {
            m_result.problems.append(
                SaveText::problem(m_request.folder + QLatin1Char('/') + QString::fromUtf8(path), reason));
        }
    }

    bool mayContinue() const { return m_token.mayContinue() && m_writer.error().ok(); }

    bool folder(const QByteArray& path, FilterState filter, std::vector<FolderIdentity>& ancestors, int depth)
    {
        FolderListing listing = m_source->list(path, m_request.linkTargets, m_token);
        if (!listing.error.isEmpty()) {
            if (path.isEmpty()) {
                m_result.error = {FileErrorKind::Other, m_request.folder, listing.error};
            } else {
                problem(path, listing.error);
            }
            return false;
        }
        std::sort(listing.entries.begin(), listing.entries.end(),
                  [](const FolderEntry& a, const FolderEntry& b) { return a.name < b.name; });
        ancestors.push_back(listing.identity);
        for (FolderEntry& entry : listing.entries) {
            if (!mayContinue()) {
                break;
            }
            this->entry(entry, path.isEmpty() ? entry.nameOnDisk() : path + '/' + entry.nameOnDisk(), filter,
                        ancestors, depth);
        }
        ancestors.pop_back();
        return true;
    }

    void entry(FolderEntry& entry, const QByteArray& path, FilterState parent, std::vector<FolderIdentity>& ancestors,
               int depth)
    {
        const QString name = QString::fromUtf8(path);
        if (m_progress) {
            m_progress(m_result.items, name);
        }
        if (!entry.error.isEmpty()) {
            problem(path, entry.error);
            return;
        }
        if (entry.isFolder()) {
            const FilterState state = m_names ? m_names->folderState(name, parent) : FilterState::Included;
            if (state == FilterState::Excluded) {
                return;
            }
            if (depth >= deepest
                || (entry.identity.isKnown()
                    && std::find(ancestors.begin(), ancestors.end(), entry.identity) != ancestors.end())) {
                problem(path, SaveText::loop());
                return;
            }
            m_pending.push_back({itemOf(entry)});
            const bool wasRead = folder(path, state, ancestors, depth + 1);
            if (!m_pending.empty()) {
                // Nothing in it was written.
                const places::PlaceItem item = m_pending.back().item;
                m_pending.pop_back();
                if (!wasRead || !m_request.emptyFolders) {
                    return;
                }
                write(SnapshotKind::Folder, item);
            }
            m_writer.end();
            return;
        }
        if (QFile::decodeName(path) == m_unfinished) {
            return; // this snapshot itself
        }
        if (m_names
            && (m_names->fileState(name, parent) == FilterState::Excluded
                || m_others->excludes(entry, *m_source, path, m_token))) {
            return;
        }
        if (m_request.crcs && entry.type == EntryType::File && !entry.crc) {
            QString reason;
            entry.crc = fileCrc({m_source, path, entry}, m_token, &reason);
            if (!entry.crc && !reason.isEmpty()) {
                problem(path, reason);
            }
        }
        if (!m_request.archiveContents || entry.type != EntryType::File || !places::isArchiveName(entry.name)) {
            write(kindOf(entry.type), itemOf(entry));
            return;
        }
        // Whether it can be opened is known before anything is written of it.
        const FolderListing inside = m_source->list(path, false, m_token);
        if (!inside.error.isEmpty()) {
            problem(path, inside.error);
            write(SnapshotKind::File, itemOf(entry));
            return;
        }
        write(SnapshotKind::Archive, itemOf(entry));
        folder(path, parent, ancestors, depth + 1);
        // What is left is empty folders in it.
        m_pending.clear();
        m_writer.end();
    }

    const SnapshotRequest& m_request;
    const JobToken& m_token;
    places::SnapshotWriter& m_writer;
    const QString m_unfinished; // relative to the folder
    SnapshotResult& m_result;
    const std::function<void(qint64, const QString&)>& m_progress;
    std::shared_ptr<const LocalFolderSource> m_source;
    std::optional<NameFilter> m_names;
    std::optional<OtherFilters> m_others;
    std::vector<Pending> m_pending;
};

} // namespace

SnapshotResult saveSnapshot(const SnapshotRequest& request, const JobToken& token,
                            const std::function<void(qint64, const QString&)>& progress)
{
    SnapshotResult result;
    AtomicFileWriter file;
    if (result.error = file.open(request.target, {}); !result.error.ok()) {
        return result;
    }
    places::SnapshotHeader header;
    header.folder = QDir::cleanPath(request.folder);
    header.when = QDateTime::currentDateTime();
    header.hasCrcs = request.crcs;
    header.followsLinks = request.linkTargets;
    places::SnapshotWriter writer(header, [&file](const QByteArray& bytes) { return file.write(bytes); });
    Saver saver(request, token, writer, QDir(request.folder).relativeFilePath(file.temporaryFile()), result, progress);
    const bool wasRead = saver.run();
    if (token.isCancelled()) {
        result.error = makeFileError(FileErrorKind::Cancelled, request.target);
    } else if (wasRead) {
        result.error = writer.finish();
    } else if (result.error.ok()) {
        result.error = writer.error();
    }
    if (result.error.ok()) {
        result.error = file.commit({});
    }
    return result;
}

} // namespace chrono_compare
