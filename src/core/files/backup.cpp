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

#include "files/backup.h"

#include "files/file_copy.h"

#include <QDir>
#include <QFileInfo>

// --- Version ------------------------------------------------------------
// backup.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

bool isSamePlace(const QString& first, const QString& second)
{
    const QFileInfo a(first);
    const QFileInfo b(second);
    return a.fileName() == b.fileName() && QDir(a.absolutePath()) == QDir(b.absolutePath());
}

} // namespace

QString backupPath(const QString& path, const BackupSettings& settings)
{
    const QFileInfo file(path);
    const QString folder = file.path() + QLatin1Char('/');
    const QString appended = path + QStringLiteral(".bak");
    // A hidden file such as .profile has no extension.
    const QString base = file.completeBaseName();
    const bool hasExtension = !base.isEmpty() && !file.suffix().isEmpty();
    QString result = appended;
    switch (settings.naming) {
    case BackupNaming::AppendBak:
        break;
    case BackupNaming::TildeExtension:
        result = hasExtension ? folder + base + QStringLiteral(".~") + file.suffix() : path + QLatin1Char('~');
        break;
    case BackupNaming::PrependTilde:
        result = folder + QLatin1Char('~') + file.fileName();
        break;
    case BackupNaming::ReplaceExtension:
        result = hasExtension ? folder + base + QStringLiteral(".bak") : appended;
        break;
    case BackupNaming::BakExtension:
        result = hasExtension ? folder + base + QStringLiteral(".bak.") + file.suffix() : appended;
        break;
    case BackupNaming::AppendTilde:
        result = path + QLatin1Char('~');
        break;
    case BackupNaming::OwnFolder:
        if (!settings.folder.isEmpty())
            result = QDir(settings.folder).filePath(file.fileName());
        break;
    }
    // abc.bak itself, or a file that lies in the backup folder.
    return isSamePlace(result, path) ? appended : result;
}

FileError makeBackup(const QString& path, const BackupSettings& settings, BackupOccasion occasion,
                     std::stop_token stop)
{
    if (!(occasion == BackupOccasion::Copy ? settings.beforeCopy : settings.beforeSave))
        return {};
    const QString backup = backupPath(path, settings);
    if (settings.naming == BackupNaming::OwnFolder)
        QDir().mkpath(QFileInfo(backup).path()); // a failure shows in the copy
    FileCopyOptions options;
    options.replaceReadOnly = true; // the backup of a read-only file is read-only too
    FileError error = copyFile(path, backup, options, stop);
    if (error.ok() || error.kind == FileErrorKind::Cancelled)
        return error;
    FileError failure = makeFileError(FileErrorKind::BackupFailed, backup);
    failure.reason += QLatin1Char(' ') + error.reason;
    return failure;
}

} // namespace chrono_compare
