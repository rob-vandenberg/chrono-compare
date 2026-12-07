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


#include "places/staging.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QStorageInfo>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <mutex>

#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// staging.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr qint64 roomToLeave = qint64(256) * 1024 * 1024;

// Every folder carries the number of the process it belongs to.
void removeLeftBehind(const QDir& folder)
{
    const QStringList names = folder.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& name : names) {
        bool isNumber = false;
        const int process = name.section(QLatin1Char('-'), 0, 0).toInt(&isNumber);
        if (isNumber && process > 0 && ::kill(process, 0) != 0 && errno == ESRCH) {
            QDir(folder.filePath(name)).removeRecursively();
        }
    }
}

QString stagingBase()
{
    static const QString base = [] {
        const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        QDir folder(cache.isEmpty() ? QDir::tempPath() : cache);
        if (!folder.mkpath(QStringLiteral("unpacked")) || !folder.cd(QStringLiteral("unpacked"))) {
            return QDir::tempPath();
        }
        ::chmod(QFile::encodeName(folder.path()).constData(), 0700);
        removeLeftBehind(folder);
        return folder.path();
    }();
    return base;
}

struct StagedFile
{
    std::shared_ptr<QTemporaryDir> folder;
    QByteArray path;

    ~StagedFile() { ::unlink(path.constData()); }
};

std::shared_ptr<QTemporaryDir> sharedFolder()
{
    static std::mutex mutex;
    static std::weak_ptr<QTemporaryDir> known;
    const std::lock_guard lock(mutex);
    std::shared_ptr<QTemporaryDir> folder = known.lock();
    if (!folder) {
        folder = makeStagingFolder();
        known = folder;
    }
    return folder;
}

} // namespace

std::shared_ptr<QTemporaryDir> makeStagingFolder()
{
    return std::make_shared<QTemporaryDir>(stagingBase() + QLatin1Char('/')
                                           + QString::number(QCoreApplication::applicationPid())
                                           + QStringLiteral("-XXXXXX"));
}

FileResult<LocalCopy> makeStagedFile()
{
    static std::atomic<quint64> next = 0;
    std::shared_ptr<QTemporaryDir> folder = sharedFolder();
    if (!folder->isValid()) {
        return placeError(stagingBase(), folder->errorString());
    }
    auto staged = std::make_shared<StagedFile>();
    const QString path = folder->filePath(QString::number(next++));
    staged->folder = std::move(folder);
    staged->path = QFile::encodeName(path);
    const int descriptor = ::open(staged->path.constData(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (descriptor < 0) {
        return makeSystemFileError(errno, path);
    }
    ::close(descriptor);
    return LocalCopy{path, staged};
}

qint64 stagingRoom()
{
    const QStorageInfo storage(stagingBase());
    return storage.isValid() ? std::max<qint64>(0, storage.bytesAvailable() - roomToLeave) : 0;
}

} // namespace chrono_compare::places
