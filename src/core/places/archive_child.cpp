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

#include "files/file_descriptor.h"

#include <QFile>

#include <csignal>
#include <cstring>

#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// archive_child.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr rlim_t mostMemory = rlim_t(6) * 1024 * 1024 * 1024;
constexpr rlim_t mostSeconds = 2 * 3600;

void limit(int resource, rlim_t most)
{
    const rlimit limits{most, most};
    ::setrlimit(resource, &limits);
}

// No memory without end, no endless loop, no core file, and no life after the program's.
void limitThisProcess()
{
    ::prctl(PR_SET_PDEATHSIG, SIGKILL);
    limit(RLIMIT_CORE, 0);
    limit(RLIMIT_CPU, mostSeconds);
    limit(RLIMIT_FSIZE, 0); // it writes no file
#if !defined(__SANITIZE_ADDRESS__)
    limit(RLIMIT_AS, mostMemory);
#endif
}

std::optional<ArchiveChildEnd> read(const char* kind, bool extracts, const QByteArray& path, ChildOutput& out)
{
    QFile input;
    if (!input.open(STDIN_FILENO, QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    QDataStream in(&input);
    in.setVersion(QDataStream::Qt_6_8);
    QString password;
    QList<quint32> numbers;
    in >> password >> numbers;
    if (in.status() != QDataStream::Ok) {
        return std::nullopt;
    }
    if (std::strcmp(kind, "chm") == 0) {
        return readChm(path, numbers, extracts, out);
    }
    if (std::strcmp(kind, "wim") == 0) {
        return readWim(path, numbers, extracts, out);
    }
    if (std::strcmp(kind, "7z") == 0) {
        return readSevenZip(path, password, numbers, extracts, out);
    }
    return std::nullopt;
}

} // namespace

QDataStream& operator<<(QDataStream& out, const ChildItem& item)
{
    return out << item.path << item.isFolder << item.isLink << item.isEncrypted << item.size << item.modified
               << item.permissions << item.hasCrc << item.crc << item.number;
}

QDataStream& operator>>(QDataStream& in, ChildItem& item)
{
    return in >> item.path >> item.isFolder >> item.isLink >> item.isEncrypted >> item.size >> item.modified
        >> item.permissions >> item.hasCrc >> item.crc >> item.number;
}

void ChildOutput::item(const ChildItem& item)
{
    QDataStream out(&m_list, QIODevice::Append);
    out.setVersion(QDataStream::Qt_6_8);
    if (m_list.isEmpty()) {
        out << archiveChildMark;
    }
    out << true << item;
}

bool ChildOutput::finishList()
{
    QDataStream out(&m_list, QIODevice::Append);
    out.setVersion(QDataStream::Qt_6_8);
    if (m_list.isEmpty()) {
        out << archiveChildMark;
    }
    out << false;
    return writeFully(m_descriptor, m_list.constData(), m_list.size()) == 0;
}

bool ChildOutput::beginFile(quint32 number, quint64 size)
{
    QByteArray head(sizeof number + sizeof size, Qt::Uninitialized);
    std::memcpy(head.data(), &number, sizeof number);
    std::memcpy(head.data() + sizeof number, &size, sizeof size);
    m_left = size;
    return writeFully(m_descriptor, head.constData(), head.size()) == 0;
}

bool ChildOutput::bytes(const void* data, quint64 count)
{
    if (count > m_left) {
        return false;
    }
    m_left -= count;
    return writeFully(m_descriptor, static_cast<const char*>(data), qint64(count)) == 0;
}

std::optional<int> runArchiveChild(int argc, char* argv[])
{
    if (argc != 5 || std::strcmp(argv[1], archiveChildSwitch) != 0) {
        return std::nullopt;
    }
    // What a library may print goes nowhere near the answer.
    const int answer = ::fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 3);
    ::dup2(STDERR_FILENO, STDOUT_FILENO);
    if (answer < 0) {
        return int(ArchiveChildEnd::Damaged);
    }
    limitThisProcess();
    ChildOutput out(answer);
    const std::optional<ArchiveChildEnd> end = read(argv[2], std::strcmp(argv[3], "extract") == 0, argv[4], out);
    return int(end.value_or(ArchiveChildEnd::Damaged));
}

} // namespace chrono_compare::places
