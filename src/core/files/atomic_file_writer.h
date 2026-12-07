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

#include "files/file_descriptor.h"
#include "files/file_stamp.h"

#include <QByteArray>

#include "places/place.h"

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// atomic_file_writer.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Writes into archives
// v0.0.2: Initial release

namespace chrono_compare {

// Writes a file next to its target and puts it in the target's place in one
// step, when it is whole and on the disk. Until then, and after any failure,
// the old file is untouched. Symbolic links are written through.
class AtomicFileWriter
{
public:
    struct Options
    {
        bool replaceReadOnly = false;
        // Permissions and timestamp come from this file instead of the replaced one.
        QString copyAttributesFrom;
        bool copyTimestamp = true; // only with copyAttributesFrom
    };
    struct CommitOptions
    {
        bool mayReplace = true;
        // The file as it was read. When it looks otherwise now, it is not replaced.
        std::optional<FileStamp> expected;
        // Runs when the new file is whole, before an existing one is replaced (backups).
        std::function<FileError(const QString& target)> beforeReplace;
    };

    AtomicFileWriter() = default;
    ~AtomicFileWriter();
    AtomicFileWriter(const AtomicFileWriter&) = delete;
    AtomicFileWriter& operator=(const AtomicFileWriter&) = delete;

    FileError open(const QString& path, const Options& options);
    FileError write(const QByteArray& bytes);
    FileError commit(const CommitOptions& options);
    // Throws the new file away; the old one stays.
    void discard();

    // The unfinished file, to be looked at before commit().
    QString temporaryFile() const;
    // Whether the target lies in an archive, or another place that is no folder on a disk.
    bool isInPlace() const { return !m_staged.path.isEmpty(); }

    // The file really written: links resolved.
    const QString& target() const { return m_target; }
    // Filled by commit().
    const FileStamp& writtenStamp() const { return m_writtenStamp; }

private:
    void takeOverAttributes();
    FileError openInPlace();
    FileError commitInPlace(const CommitOptions& options);

    QString m_path;
    QString m_target;
    QByteArray m_encodedTarget;
    QByteArray m_temporary; // empty: there is none
    Options m_options;
    FileDescriptor m_descriptor;
    bool m_targetExists = false;
    FileStamp m_writtenStamp;
    places::LocalCopy m_staged; // for a place
};

// Where a chain of symbolic links ends, also when nothing is there.
FileResult<QString> resolveSymbolicLinks(const QString& path);
// Puts a directory's changed entries on the disk, as far as the file system can.
void flushFolderOf(const QByteArray& encodedPath);
// Another name in the same folder, with the mark of this program's unfinished files.
QByteArray temporaryNameBeside(const QByteArray& encodedPath);
// Renames; false with errno EEXIST when something is there and mayReplace is false.
bool renameInPlace(const QByteArray& from, const QByteArray& to, bool mayReplace);

} // namespace chrono_compare
