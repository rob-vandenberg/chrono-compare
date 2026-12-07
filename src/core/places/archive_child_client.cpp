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


#include "places/archive_child_client.h"

#include <QCoreApplication>
#include <QDir>
#include <QProcess>

#include <algorithm>
#include <cstring>

// --- Version ------------------------------------------------------------
// archive_child_client.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr int pollMilliseconds = 50;
constexpr qint64 longestList = qint64(1) * 1024 * 1024 * 1024;

QString nameOf(ArchiveChildKind kind)
{
    switch (kind) {
    case ArchiveChildKind::Chm:
        return QStringLiteral("chm");
    case ArchiveChildKind::Wim:
        return QStringLiteral("wim");
    case ArchiveChildKind::SevenZip:
        break;
    }
    return QStringLiteral("7z");
}

} // namespace

ChildTrouble ArchiveChildJob::run(const char* action, const QList<quint32>& numbers,
                                  const std::function<bool(const QByteArray&)>& take) const
{
    QProcess child;
    child.setStandardErrorFile(QProcess::nullDevice());
    child.start(QCoreApplication::applicationFilePath(),
                {QLatin1String(archiveChildSwitch), nameOf(kind), QLatin1String(action),
                 QDir::current().absoluteFilePath(file)});
    if (!child.waitForStarted()) {
        return ChildTrouble::Damaged;
    }
    QByteArray question;
    QDataStream out(&question, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_6_8);
    out << password.value_or(QString()) << numbers;
    child.write(question);
    child.closeWriteChannel();
    const auto endWith = [&child](ChildTrouble trouble) {
        child.kill();
        child.waitForFinished();
        return trouble;
    };
    for (;;) {
        if (stop && stop()) {
            return endWith(ChildTrouble::Cancelled);
        }
        const bool hasMore = child.waitForReadyRead(pollMilliseconds);
        if (const QByteArray bytes = child.readAllStandardOutput(); !bytes.isEmpty() && !take(bytes)) {
            return endWith(stop && stop() ? ChildTrouble::Cancelled : ChildTrouble::TooLarge);
        }
        if (!hasMore && child.state() == QProcess::NotRunning && child.bytesAvailable() == 0) {
            break;
        }
    }
    if (child.exitStatus() != QProcess::NormalExit) {
        return ChildTrouble::Damaged;
    }
    switch (ArchiveChildEnd(child.exitCode())) {
    case ArchiveChildEnd::Good:
        return ChildTrouble::None;
    case ArchiveChildEnd::NeedsPassword:
        return ChildTrouble::NeedsPassword;
    case ArchiveChildEnd::WrongPassword:
        return ChildTrouble::WrongPassword;
    case ArchiveChildEnd::Damaged:
        break;
    }
    return ChildTrouble::Damaged;
}

ChildTrouble ArchiveChildJob::list(std::vector<ChildItem>& items) const
{
    QByteArray answer;
    const ChildTrouble trouble = run("list", {}, [&answer](const QByteArray& bytes) {
        answer += bytes;
        return answer.size() <= longestList;
    });
    if (trouble != ChildTrouble::None) {
        return trouble;
    }
    QDataStream in(answer);
    in.setVersion(QDataStream::Qt_6_8);
    quint32 mark = 0;
    in >> mark;
    for (bool more = mark == archiveChildMark; more;) {
        in >> more;
        if (more) {
            in >> items.emplace_back();
        }
        more = more && in.status() == QDataStream::Ok;
    }
    return mark == archiveChildMark && in.status() == QDataStream::Ok ? ChildTrouble::None : ChildTrouble::Damaged;
}

ChildTrouble ArchiveChildJob::extract(const QList<quint32>& numbers, const Sink& sink) const
{
    struct Head
    {
        quint32 number = 0;
        quint64 size = 0;
    };
    constexpr qsizetype headSize = sizeof(quint32) + sizeof(quint64);
    QByteArray waiting;
    bool isInFile = false;
    quint64 left = 0;
    const ChildTrouble trouble = run("extract", numbers, [&](const QByteArray& bytes) {
        waiting += bytes;
        for (;;) {
            if (!isInFile) {
                if (waiting.size() < headSize) {
                    return true;
                }
                Head head;
                std::memcpy(&head.number, waiting.constData(), sizeof head.number);
                std::memcpy(&head.size, waiting.constData() + sizeof head.number, sizeof head.size);
                waiting.remove(0, headSize);
                left = head.size;
                isInFile = true;
                if (!sink.begin(head.number, qint64(std::min<quint64>(head.size, quint64(1) << 62)))) {
                    return false;
                }
            }
            const qsizetype taken = qsizetype(std::min<quint64>(left, quint64(waiting.size())));
            if (taken > 0 && !sink.bytes(waiting.first(taken))) {
                return false;
            }
            waiting.remove(0, taken);
            left -= quint64(taken);
            if (left > 0) {
                return true;
            }
            isInFile = false;
            if (!sink.end()) {
                return false;
            }
        }
    });
    if (trouble == ChildTrouble::None && (isInFile || !waiting.isEmpty())) {
        return ChildTrouble::Damaged;
    }
    return trouble;
}

} // namespace chrono_compare::places
