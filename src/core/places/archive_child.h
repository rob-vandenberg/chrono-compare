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

#include "places/place.h"

#include <QDataStream>

#include <optional>

// --- Version ------------------------------------------------------------
// archive_child.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

// Archives that a C library reads in one long call are read in a process of our own program, so that a file that
// crashes it fails alone, and a person who cancels does not wait for it.
//
// The program is started with archiveChildSwitch, the kind, "list" or "extract", and the path. It reads from its
// standard input, by a QDataStream of version Qt_6_8: QString password (null: none), QList<quint32> numbers.
// list answers, by a QDataStream: quint32 archiveChildMark, then each item as bool true and ChildItem, then false.
// extract answers for each number, in any order: quint32 number, quint64 size, and the bytes, as the machine has
// them. How it ended is the exit code.
enum class ArchiveChildKind { Chm, Wim, SevenZip };
enum class ArchiveChildEnd : int { Good = 0, Damaged = 1, NeedsPassword = 2, WrongPassword = 3 };

constexpr quint32 archiveChildMark = 0x43434131;
constexpr const char* archiveChildSwitch = "--read-archive-for-the-program";

struct ChildItem
{
    QString path;
    bool isFolder = false;
    bool isLink = false;
    bool isEncrypted = false;
    qint64 size = 0;
    qint64 modified = 0; // milliseconds
    quint32 permissions = 0;
    bool hasCrc = false;
    quint32 crc = 0;
    quint32 number = 0;
};
QDataStream& operator<<(QDataStream& out, const ChildItem& item);
QDataStream& operator>>(QDataStream& in, ChildItem& item);

// Where the child puts its answer.
class ChildOutput
{
public:
    explicit ChildOutput(int descriptor) : m_descriptor(descriptor) {}

    void item(const ChildItem& item);
    bool finishList(); // after the last item
    bool beginFile(quint32 number, quint64 size);
    bool bytes(const void* data, quint64 count);
    bool endFile() const { return m_left == 0; } // whether all that was announced came
    int descriptor() const { return m_descriptor; }
    // What another wrote into the descriptor for the current file.
    void wroteElsewhere() { m_left = 0; }

private:
    int m_descriptor;
    QByteArray m_list;
    quint64 m_left = 0;
};

// The three readers, in the child; an empty list of numbers with extracts false lists.
ArchiveChildEnd readChm(const QByteArray& path, const QList<quint32>& numbers, bool extracts, ChildOutput& out);
ArchiveChildEnd readWim(const QByteArray& path, const QList<quint32>& numbers, bool extracts, ChildOutput& out);
ArchiveChildEnd readSevenZip(const QByteArray& path, const QString& password, const QList<quint32>& numbers,
                             bool extracts, ChildOutput& out);

// When the program was started to read an archive: reads it, and the answer is the exit code. To be asked before
// anything else, also before Qt.
std::optional<int> runArchiveChild(int argc, char* argv[]);

} // namespace chrono_compare::places
