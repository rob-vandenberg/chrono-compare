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


#include "places/archive_child.h"

#include <QStringList>

#include <wimlib.h>

#include <memory>
#include <vector>

#include <unistd.h>

// --- Version ------------------------------------------------------------
// archive_child_wim.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

struct Found
{
    int image = 0;
    QByteArray path;
    quint64 size = 0;
    bool isFile = false;
};

struct Walk
{
    int image = 0;
    QString folder; // of the image, when there are several
    std::vector<Found> found;
    ChildOutput* list = nullptr; // null: only found is filled
};

int visit(const wimlib_dir_entry* entry, void* context)
{
    auto& walk = *static_cast<Walk*>(context);
    const quint32 number = quint32(walk.found.size());
    const bool isFolder = (entry->attributes & WIMLIB_FILE_ATTRIBUTE_DIRECTORY) != 0;
    const bool isLink = (entry->attributes & WIMLIB_FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    const quint64 size = isFolder || isLink ? 0 : entry->streams[0].resource.uncompressed_size;
    walk.found.push_back({walk.image, entry->full_path, size, !isFolder && !isLink});
    if (walk.list) {
        ChildItem item;
        item.path = walk.folder + QString::fromUtf8(entry->full_path);
        item.isFolder = isFolder && !isLink;
        item.isLink = isLink;
        item.size = qint64(size);
        const qint64 seconds = qint64(quint32(entry->last_write_time.tv_sec))
            | (qint64(entry->last_write_time_high) << 32);
        item.modified = (sizeof entry->last_write_time.tv_sec == 8 ? qint64(entry->last_write_time.tv_sec) : seconds)
                * 1000
            + entry->last_write_time.tv_nsec / 1'000'000;
        const bool isReadOnly = (entry->attributes & WIMLIB_FILE_ATTRIBUTE_READONLY) != 0;
        item.permissions = entry->unix_mode ? entry->unix_mode & 07777
            : item.isFolder                 ? 0755
            : isReadOnly                    ? 0444
                                            : 0644;
        item.number = number;
        walk.list->item(item);
    }
    return 0;
}

bool extract(WIMStruct* wim, const Found& file, quint32 number, ChildOutput& out)
{
    if (!file.isFile || !out.beginFile(number, file.size)) {
        return false;
    }
    if (file.size == 0) {
        return true;
    }
    // The library writes it to the standard output, which is the answer as long as this takes.
    const int printed = ::dup(STDOUT_FILENO);
    ::dup2(out.descriptor(), STDOUT_FILENO);
    const char* const paths[] = {file.path.constData()};
    const int result = wimlib_extract_paths(wim, file.image, ".", paths, 1,
                                            WIMLIB_EXTRACT_FLAG_TO_STDOUT);
    ::dup2(printed, STDOUT_FILENO);
    ::close(printed);
    out.wroteElsewhere();
    return result == 0;
}

} // namespace

ArchiveChildEnd readWim(const QByteArray& path, const QList<quint32>& numbers, bool extracts, ChildOutput& out)
{
    wimlib_set_print_errors(false);
    WIMStruct* opened = nullptr;
    if (wimlib_open_wim(path.constData(), 0, &opened) != 0) {
        return ArchiveChildEnd::Damaged;
    }
    const std::unique_ptr<WIMStruct, decltype(&wimlib_free)> wim(opened, &wimlib_free);
    wimlib_wim_info info{};
    wimlib_get_wim_info(wim.get(), &info);
    if (info.total_parts > 1) {
        // install.swm, install2.swm, install3.swm: the others as far as they are there.
        const QByteArray glob = path.first(path.size() - 4) + "*.swm";
        const char* const globs[] = {glob.constData()};
        wimlib_reference_resource_files(wim.get(), globs, 1, WIMLIB_REF_FLAG_GLOB_ENABLE, 0);
    }
    Walk walk;
    walk.list = extracts ? nullptr : &out;
    for (walk.image = 1; walk.image <= int(info.image_count); ++walk.image) {
        walk.folder = info.image_count > 1 ? QString::number(walk.image) : QString();
        if (wimlib_iterate_dir_tree(wim.get(), walk.image, "/",
                                    WIMLIB_ITERATE_DIR_TREE_FLAG_RECURSIVE | WIMLIB_ITERATE_DIR_TREE_FLAG_CHILDREN,
                                    &visit, &walk)
            != 0) {
            return ArchiveChildEnd::Damaged;
        }
    }
    if (!extracts) {
        return out.finishList() ? ArchiveChildEnd::Good : ArchiveChildEnd::Damaged;
    }
    for (const quint32 number : numbers) {
        if (number >= walk.found.size() || !extract(wim.get(), walk.found[number], number, out)) {
            return ArchiveChildEnd::Damaged;
        }
    }
    return ArchiveChildEnd::Good;
}

} // namespace chrono_compare::places
