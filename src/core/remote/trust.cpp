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

#include "remote/trust.h"

#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QSet>

#include <mutex>
#include <utility>

// --- Version ------------------------------------------------------------
// trust.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote::trust {

namespace {

constexpr qint64 largestFile = 4 * 1024 * 1024;
constexpr int lockWait = 5000; // milliseconds

struct Kept
{
    std::mutex mutex; // of what is below
    std::mutex asking; // one question at a time
    QString file;
    QHash<QString, Known> thisRun; // what is trusted until the program ends
    QSet<QString> refused;
    Asker asker;
};

Kept& kept()
{
    static Kept all;
    return all;
}

QString groupOf(Kind kind)
{
    return kind == Kind::Certificate ? QStringLiteral("certificates") : QStringLiteral("ssh-host-keys");
}

QJsonObject readFile(const QString& path)
{
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly) || file.size() > largestFile) {
        return {};
    }
    return QJsonDocument::fromJson(file.readAll()).object();
}

void store(const QString& path, const Question& question)
{
    if (path.isEmpty()) {
        return;
    }
    // Several running programs may add to it.
    QLockFile lock(path + QLatin1String(".lock"));
    if (!lock.tryLock(lockWait)) {
        return;
    }
    QJsonObject contents = readFile(path);
    if (contents.isEmpty() && QFile::exists(path)) {
        // What cannot be read is kept beside it.
        QFile::remove(path + QLatin1String(".damaged"));
        if (!QFile::rename(path, path + QLatin1String(".damaged"))) {
            return;
        }
    }
    QJsonObject group = contents.value(groupOf(question.kind)).toObject();
    group.insert(question.server, QJsonObject{{QStringLiteral("fingerprint"), question.fingerprint},
                                              {QStringLiteral("type"), question.type}});
    contents.insert(groupOf(question.kind), group);
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(contents).toJson()) > 0) {
        file.commit();
    }
}

} // namespace

void setAsker(Asker asker)
{
    const std::lock_guard lock(kept().mutex);
    kept().asker = std::move(asker);
}

void setFile(const QString& path)
{
    const std::lock_guard lock(kept().mutex);
    kept().file = path;
    kept().thisRun.clear();
    kept().refused.clear();
}

Known knownOf(Kind kind, const QString& server)
{
    QString path;
    {
        const std::lock_guard lock(kept().mutex);
        const auto found = kept().thisRun.constFind(groupOf(kind) + server);
        if (found != kept().thisRun.cend()) {
            return *found;
        }
        path = kept().file;
    }
    const QJsonObject entry = readFile(path).value(groupOf(kind)).toObject().value(server).toObject();
    return {entry.value(QLatin1String("fingerprint")).toString(), entry.value(QLatin1String("type")).toString()};
}

bool isTrusted(Question question, const places::StopRequested& stop)
{
    Kept& all = kept();
    const std::lock_guard oneAtATime(all.asking);
    const Known known = knownOf(question.kind, question.server);
    if (!known.fingerprint.isEmpty() && known.fingerprint == question.fingerprint) {
        return true;
    }
    question.knownFingerprint = known.fingerprint;
    const QString id = groupOf(question.kind) + question.server;
    Asker asker;
    QString path;
    {
        const std::lock_guard lock(all.mutex);
        if (all.refused.contains(id + question.fingerprint) || !all.asker) {
            return false;
        }
        asker = all.asker;
        path = all.file;
    }
    const Answer answer = asker(question, stop);
    if (answer == Answer::Always) {
        store(path, question);
    }
    const std::lock_guard lock(all.mutex);
    if (answer == Answer::Refused) {
        if (!stop || !stop()) {
            all.refused.insert(id + question.fingerprint);
        }
        return false;
    }
    all.thisRun.insert(id, {question.fingerprint, question.type});
    return true;
}

void forgetRefusals()
{
    const std::lock_guard lock(kept().mutex);
    kept().refused.clear();
}

} // namespace chrono_compare::remote::trust
