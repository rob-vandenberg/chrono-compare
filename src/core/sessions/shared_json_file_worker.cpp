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


#include "sessions/shared_json_file_worker.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>
#include <QTimer>

#include <sys/stat.h>

#include <chrono>
#include <utility>

// --- Version ------------------------------------------------------------
// shared_json_file_worker.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

using namespace std::chrono_literals;

const QString versionKey = QStringLiteral("version");
constexpr int formatVersion = 1;
constexpr qint64 largestFile = 64 * 1024 * 1024;
constexpr auto lockPatience = 3s;
constexpr auto retryAfter = 10s;

} // namespace

SharedJsonFileWorker::SharedJsonFileWorker(const QString& path)
    : m_path(path)
{
}

void SharedJsonFileWorker::start()
{
    const QString folder = QFileInfo(m_path).path();
    if (!QDir().mkpath(folder)) {
        report(tr("The settings folder %1 cannot be made.").arg(folder));
    }
    // The folder, because each write puts a new file there.
    auto* watcher = new QFileSystemWatcher({folder}, this);
    connect(watcher, &QFileSystemWatcher::directoryChanged, this, &SharedJsonFileWorker::readIfChanged);
    m_stamp = stamp();
    QJsonObject contents;
    const Reading reading = read(contents);
    if (reading == Reading::Good) {
        m_contents = contents;
    } else if (reading == Reading::Damaged) {
        report(tr("%1 is damaged. It is kept under another name when something is saved.").arg(m_path));
    }
    emit contentsRead(m_contents, 0);
}

void SharedJsonFileWorker::add(const SharedJsonFile::Change& change)
{
    m_pending.push_back(change);
    writePending();
}

// Which file it is, its size and its time: another one after every write of whoever wrote it.
QByteArray SharedJsonFileWorker::stamp() const
{
    struct stat status{};
    if (::stat(QFile::encodeName(m_path).constData(), &status) != 0) {
        return {};
    }
    QByteArray stamp;
    for (const auto part : {static_cast<qint64>(status.st_ino), static_cast<qint64>(status.st_size),
                            static_cast<qint64>(status.st_mtim.tv_sec), static_cast<qint64>(status.st_mtim.tv_nsec)}) {
        stamp += QByteArray::number(part) + ' ';
    }
    return stamp;
}

SharedJsonFileWorker::Reading SharedJsonFileWorker::read(QJsonObject& contents)
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        // Not there, as against not to be seen in a folder that cannot be entered.
        if (!QFileInfo::exists(m_path) && QFileInfo(QFileInfo(m_path).path()).isExecutable()) {
            return Reading::Missing;
        }
        report(tr("%1 cannot be read: %2").arg(m_path, file.errorString()));
        return Reading::Failed;
    }
    if (file.size() > largestFile) {
        return Reading::Damaged;
    }
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        report(tr("%1 cannot be read: %2").arg(m_path, file.errorString()));
        return Reading::Failed;
    }
    const QJsonDocument document = QJsonDocument::fromJson(bytes);
    if (!document.isObject()) {
        return Reading::Damaged;
    }
    if (document.object().value(versionKey).toInt(formatVersion) > formatVersion) {
        report(tr("%1 was written by a newer version of the program, so nothing is saved in it.").arg(m_path));
        return Reading::Failed;
    }
    contents = document.object();
    return Reading::Good;
}

bool SharedJsonFileWorker::putAsideDamaged()
{
    const QString time = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
    if (QFile::rename(m_path, QStringLiteral("%1.damaged-%2").arg(m_path, time))) {
        return true;
    }
    report(tr("%1 is damaged and cannot be put aside, so nothing is saved.").arg(m_path));
    return false;
}

bool SharedJsonFileWorker::write(const QJsonObject& contents)
{
    QSaveFile file(m_path);
    const QByteArray bytes = QJsonDocument(contents).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        report(tr("%1 cannot be saved: %2").arg(m_path, file.errorString()));
        return false;
    }
    m_stamp = stamp();
    return true;
}

bool SharedJsonFileWorker::tryWritePending()
{
    QLockFile lock(m_path + QStringLiteral(".lock"));
    if (!lock.tryLock(lockPatience)) {
        report(tr("%1 cannot be saved: its folder cannot be written to.").arg(m_path));
        return false;
    }
    QJsonObject contents;
    const Reading reading = read(contents);
    if (reading == Reading::Failed || (reading == Reading::Damaged && !putAsideDamaged())) {
        return false;
    }
    if (reading == Reading::Damaged) {
        // What was last read whole is better than nothing.
        contents = m_contents;
    }
    for (const SharedJsonFile::Change& change : m_pending) {
        contents = change(contents);
    }
    contents.insert(versionKey, formatVersion);
    if (!write(contents)) {
        return false;
    }
    m_contents = contents;
    return true;
}

void SharedJsonFileWorker::writePending()
{
    if (m_pending.empty()) {
        return;
    }
    if (!tryWritePending()) {
        if (!std::exchange(m_retryComes, true)) {
            QTimer::singleShot(retryAfter, this, [this] {
                m_retryComes = false;
                writePending();
            });
        }
        return;
    }
    const int made = static_cast<int>(m_pending.size());
    m_pending.clear();
    report({});
    emit contentsRead(m_contents, made);
}

void SharedJsonFileWorker::readIfChanged()
{
    const QByteArray now = stamp();
    if (now == m_stamp) {
        return;
    }
    m_stamp = now;
    QJsonObject contents;
    if (read(contents) == Reading::Good) {
        m_contents = contents;
        emit contentsRead(m_contents, 0);
    }
}

void SharedJsonFileWorker::report(const QString& problem)
{
    if (problem != m_problem) {
        m_problem = problem;
        emit problemChanged(problem);
    }
}

} // namespace chrono_compare
