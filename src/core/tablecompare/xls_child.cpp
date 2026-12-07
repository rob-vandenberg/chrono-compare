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

#include "tablecompare/xls_child.h"

#include <QByteArray>
#include <QDataStream>
#include <QFile>
#include <QList>

#include <xls.h>

#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// xls_child.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

using namespace xls;

constexpr qint64 largestFile = qint64(512) * 1024 * 1024; // an .xls file ends long before
constexpr rlim_t mostMemory = rlim_t(3) * 1024 * 1024 * 1024;
constexpr rlim_t mostSeconds = 60;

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

void writeFormats(QDataStream& out, const xlsWorkBook& book)
{
    QList<QByteArray> formats;
    for (DWORD style = 0; style < book.xfs.count; ++style) {
        const WORD number = book.xfs.xf[style].format;
        QByteArray format = '=' + QByteArray::number(number);
        for (DWORD i = 0; i < book.formats.count; ++i) {
            if (book.formats.format[i].index == number && book.formats.format[i].value) {
                format = book.formats.format[i].value;
                break;
            }
        }
        formats.append(format);
    }
    out << formats;
}

void writeCell(QDataStream& out, const xlsCell& cell, WORD row, WORD column)
{
    const auto begin = [&](XlsCellKind kind) -> QDataStream& { return out << kind << row << column; };
    const bool isFormula = cell.id == XLS_RECORD_FORMULA || cell.id == XLS_RECORD_FORMULA_ALT;
    const bool isNumber = cell.id == XLS_RECORD_RK || cell.id == XLS_RECORD_MULRK || cell.id == XLS_RECORD_NUMBER
        || (isFormula && cell.l == 0);
    const bool mayBeOther = isFormula || cell.id == XLS_RECORD_BOOLERR;
    if (isNumber) {
        begin(XlsCellKind::Number) << cell.d << cell.xf;
    } else if (!cell.str || !*cell.str) {
        return;
    } else if (mayBeOther && std::strcmp(cell.str, "bool") == 0) {
        begin(XlsCellKind::Boolean) << (cell.d != 0);
    } else if (mayBeOther && std::strcmp(cell.str, "error") == 0) {
        begin(XlsCellKind::Error) << quint8(cell.d >= 0 && cell.d < 256 ? cell.d : 0);
    } else {
        begin(XlsCellKind::Text) << QByteArray(cell.str);
    }
}

bool writeSheet(QDataStream& out, xlsWorkBook& book, DWORD number)
{
    const std::unique_ptr<xlsWorkSheet, decltype(&xls_close_WS)> sheet(xls_getWorkSheet(&book, int(number)),
                                                                      &xls_close_WS);
    if (!sheet || xls_parseWorkSheet(sheet.get()) != LIBXLS_OK) {
        return false;
    }
    out << quint8(1) << QByteArray(book.sheets.sheet[number].name);
    for (DWORD row = 0; row <= sheet->rows.lastrow; ++row) {
        for (DWORD column = 0; column <= sheet->rows.lastcol; ++column) {
            if (const xlsCell* cell = xls_cell(sheet.get(), WORD(row), WORD(column))) {
                writeCell(out, *cell, WORD(row), WORD(column));
            }
        }
    }
    out << XlsCellKind::End;
    return true;
}

XlsChildAnswer writeTables(QDataStream& out, const QByteArray& bytes)
{
    xls_error_t error = LIBXLS_OK;
    const std::unique_ptr<xlsWorkBook, decltype(&xls_close_WB)> book(
        xls_open_buffer(reinterpret_cast<const unsigned char*>(bytes.constData()), size_t(bytes.size()), "UTF-8",
                        &error),
        &xls_close_WB);
    if (!book) {
        // A newer spreadsheet with a password is a file of this kind around it.
        const char16_t name[] = u"EncryptedPackage";
        const bool isEncrypted = error == LIBXLS_ERROR_UNSUPPORTED_ENCRYPTION
            || bytes.contains(QByteArray::fromRawData(reinterpret_cast<const char*>(name), sizeof(name)));
        return isEncrypted ? XlsChildAnswer::Encrypted : XlsChildAnswer::Damaged;
    }
    out << xlsChildMark << XlsChildAnswer::Tables << bool(book->is1904);
    writeFormats(out, *book);
    for (DWORD number = 0; number < book->sheets.count; ++number) {
        // The others are charts and programs. The library takes the kind for the visibility, and the other way
        // round.
        if (book->sheets.sheet[number].visibility == 0 && !writeSheet(out, *book, number)) {
            return XlsChildAnswer::Damaged;
        }
    }
    out << quint8(0);
    return XlsChildAnswer::Tables;
}

int readXls(const char* path)
{
    // What the library may print goes nowhere near the answer.
    const int answer = ::fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 3);
    ::dup2(STDERR_FILENO, STDOUT_FILENO);
    limitThisProcess();
    QFile output;
    QFile input(QFile::decodeName(path));
    if (answer < 0 || !output.open(answer, QIODevice::WriteOnly, QFileDevice::AutoCloseHandle)
        || !input.open(QIODevice::ReadOnly) || input.size() > largestFile) {
        return 1;
    }
    const QByteArray bytes = input.readAll();
    QDataStream out(&output);
    out.setVersion(QDataStream::Qt_6_8);
    const XlsChildAnswer ended = writeTables(out, bytes);
    if (ended == XlsChildAnswer::Damaged && output.pos() > 0) {
        return 1; // in the middle of an answer
    }
    if (ended != XlsChildAnswer::Tables) {
        out << xlsChildMark << ended;
    }
    return output.flush() && out.status() == QDataStream::Ok ? 0 : 1;
}

} // namespace

std::optional<int> runXlsChild(int argc, char* argv[])
{
    if (argc != 3 || std::strcmp(argv[1], xlsChildSwitch) != 0) {
        return std::nullopt;
    }
    return readXls(argv[2]);
}

} // namespace chrono_compare
