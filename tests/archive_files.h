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

#include <QByteArray>
#include <QFile>
#include <QList>
#include <QString>

#include <archive.h>
#include <archive_entry.h>

// --- Version ------------------------------------------------------------
// archive_files.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare {

struct ArchivedFile
{
    QByteArray name; // a folder ends with /
    QByteArray bytes{};
    qint64 seconds = 1'000'000'000;
    int permissions = 0644;
    QByteArray linkTarget{};
};

// Makes an archive as other programs make them; the password only for zip.
inline bool writeArchive(const QString& path, const QList<ArchivedFile>& files, int format, int filter = 0,
                         const char* password = nullptr)
{
    archive* out = archive_write_new();
    archive_write_set_format(out, format);
    if (filter) {
        archive_write_add_filter(out, filter);
    }
    if (password) {
        archive_write_set_passphrase(out, password);
        archive_write_set_options(out, "zip:encryption=aes256");
    }
    bool ok = archive_write_open_filename(out, QFile::encodeName(path).constData()) == ARCHIVE_OK;
    for (const ArchivedFile& file : files) {
        archive_entry* entry = archive_entry_new();
        archive_entry_set_pathname(entry, file.name.constData());
        archive_entry_set_mtime(entry, file.seconds, 0);
        archive_entry_set_perm(entry, mode_t(file.permissions));
        archive_entry_set_filetype(entry, file.name.endsWith('/')       ? AE_IFDIR
                                          : !file.linkTarget.isEmpty() ? AE_IFLNK
                                                                       : AE_IFREG);
        if (!file.linkTarget.isEmpty()) {
            archive_entry_set_symlink(entry, file.linkTarget.constData());
        }
        archive_entry_set_size(entry, file.bytes.size());
        ok = ok && archive_write_header(out, entry) >= ARCHIVE_WARN;
        if (!file.bytes.isEmpty()) {
            ok = ok && archive_write_data(out, file.bytes.constData(), size_t(file.bytes.size())) == file.bytes.size();
        }
        archive_entry_free(entry);
    }
    ok = archive_write_close(out) == ARCHIVE_OK && ok;
    archive_write_free(out);
    return ok;
}

// The names in the order of the archive, each with its contents, time and permissions.
inline QList<ArchivedFile> readArchive(const QString& path)
{
    QList<ArchivedFile> files;
    archive* in = archive_read_new();
    archive_read_support_filter_all(in);
    archive_read_support_format_all(in);
    if (archive_read_open_filename(in, QFile::encodeName(path).constData(), 64 * 1024) == ARCHIVE_OK) {
        archive_entry* entry = nullptr;
        while (archive_read_next_header(in, &entry) == ARCHIVE_OK) {
            ArchivedFile file{archive_entry_pathname(entry)};
            file.seconds = archive_entry_mtime(entry);
            file.permissions = int(archive_entry_perm(entry));
            char piece[4096];
            for (la_ssize_t got; (got = archive_read_data(in, piece, sizeof piece)) > 0;) {
                file.bytes.append(piece, got);
            }
            files.append(file);
        }
    }
    archive_read_free(in);
    return files;
}

inline QByteArrayList archiveNames(const QString& path)
{
    QByteArrayList names;
    const QList<ArchivedFile> files = readArchive(path);
    for (const ArchivedFile& file : files) {
        names.append(file.name);
    }
    return names;
}

} // namespace chrono_compare
