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

#include <QtGlobal>

#include <optional>

// --- Version ------------------------------------------------------------
// xls_child.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

// What an .xls file holds is read by a C library in a process of its own, so that a file that crashes it fails
// alone. What the two say to each other, through a pipe, with a QDataStream of version Qt_6_8:
//   quint32 xlsChildMark, quint8 XlsChildAnswer, and when it is Tables: bool (starts in 1904), QList<QByteArray>
//   (the format of each style: its code, or "=" and the number of a built-in one);
//   for each sheet: quint8 1, QByteArray name, its cells, quint8 XlsCellKind::End; and quint8 0 after the last;
//   for each cell: quint8 XlsCellKind, quint16 row, quint16 column, and what its kind says.
enum class XlsChildAnswer : quint8 { Tables, Damaged, Encrypted };
enum class XlsCellKind : quint8 {
    End,
    Text, // QByteArray, UTF-8
    Number, // double, quint16 style
    Boolean, // bool
    Error, // quint8 code
};
constexpr quint32 xlsChildMark = 0x43435831;
constexpr const char* xlsChildSwitch = "--read-xls-for-the-program";

// When the program was started to read an .xls file: reads it, and the answer is the exit code. To be asked before
// anything else, also before Qt.
std::optional<int> runXlsChild(int argc, char* argv[]);

} // namespace chrono_compare
