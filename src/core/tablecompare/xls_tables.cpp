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

#include "tablecompare/xls_tables.h"

#include "places/places.h"

#include "tablecompare/spreadsheet_number_format.h"
#include "tablecompare/spreadsheet_package.h"
#include "tablecompare/spreadsheet_tables.h"
#include "tablecompare/xls_child.h"

#include <QCoreApplication>
#include <QDataStream>
#include <QDeadlineTimer>
#include <QDir>
#include <QProcess>

// --- Version ------------------------------------------------------------
// xls_tables.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Reads what lies in an archive
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 longestAnswer = qint64(1024) * 1024 * 1024;
constexpr int moment = 50; // milliseconds between two looks at whether it was cancelled

QString errorText(quint8 code)
{
    switch (code) {
    case 0x00:
        return QStringLiteral("#NULL!");
    case 0x07:
        return QStringLiteral("#DIV/0!");
    case 0x0f:
        return QStringLiteral("#VALUE!");
    case 0x17:
        return QStringLiteral("#REF!");
    case 0x1d:
        return QStringLiteral("#NAME?");
    case 0x24:
        return QStringLiteral("#NUM!");
    default:
        return QStringLiteral("#N/A");
    }
}

// What the child says. It is killed when it takes too long, says too much or is not wanted any more.
QByteArray answerOfChild(const QString& path, const std::stop_token& stop)
{
    const XlsChildProgram& program = XlsChildProgram::instance();
    const FileResult<places::LocalCopy> file = places::namedCopy(path, [&stop] { return stop.stop_requested(); });
    if (!file.ok()) {
        throw SpreadsheetProblem{file.error};
    }
    QProcess child;
    child.setStandardErrorFile(QProcess::nullDevice());
    child.setStandardInputFile(QProcess::nullDevice());
    child.start(program.path.isEmpty() ? QCoreApplication::applicationFilePath() : program.path,
                {QLatin1String(xlsChildSwitch), QDir::current().absoluteFilePath(file.value->path)}, QIODevice::ReadOnly);
    const auto end = [&child](const FileError& error) {
        child.kill();
        child.waitForFinished();
        throw SpreadsheetProblem{error};
    };
    QByteArray answer;
    const QDeadlineTimer deadline(program.mostTime);
    while (child.state() != QProcess::NotRunning) {
        if (stop.stop_requested()) {
            end(makeFileError(FileErrorKind::Cancelled, path));
        }
        if (deadline.hasExpired() || answer.size() > longestAnswer) {
            end({FileErrorKind::Other, path,
                 QCoreApplication::translate("chrono_compare::SpreadsheetSource",
                                             "This spreadsheet is too large to be read.")});
        }
        if (child.state() == QProcess::Starting) {
            child.waitForStarted(moment);
        } else {
            child.waitForReadyRead(moment);
        }
        answer += child.readAllStandardOutput();
    }
    answer += child.readAllStandardOutput();
    if (child.error() == QProcess::FailedToStart) {
        end({FileErrorKind::Other, path,
             QCoreApplication::translate("chrono_compare::SpreadsheetSource",
                                         "The part of the program that reads this file could not be started.")});
    }
    if (child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0) {
        damagedSpreadsheet();
    }
    return answer;
}

class AnswerReader
{
public:
    AnswerReader(const QByteArray& answer, const TableValueReader& region, const std::stop_token& stop)
        : m_in(answer), m_region(region), m_stop(stop)
    {
        m_in.setVersion(QDataStream::Qt_6_8);
    }

    std::vector<TableSheet> run()
    {
        if (take<quint32>() != xlsChildMark) {
            damagedSpreadsheet();
        }
        const auto kind = take<XlsChildAnswer>();
        if (kind == XlsChildAnswer::Encrypted) {
            encryptedSpreadsheet();
        }
        if (kind != XlsChildAnswer::Tables) {
            damagedSpreadsheet();
        }
        m_startsIn1904 = take<bool>();
        for (const QByteArray& format : take<QList<QByteArray>>()) {
            m_formats.append(format.startsWith('=') ? builtInNumberFormat(format.mid(1).toInt(), m_region)
                                                    : QString::fromUtf8(format));
        }
        while (take<quint8>() == 1) {
            readSheet();
        }
        return m_tables.take();
    }

private:
    template <typename Value>
    Value take()
    {
        Value value{};
        m_in >> value;
        if (m_in.status() != QDataStream::Ok) {
            damagedSpreadsheet();
        }
        return value;
    }

    // The cells come row by row.
    void readSheet()
    {
        m_tables.beginSheet(QString::fromUtf8(take<QByteArray>()));
        int row = 0;
        QStringList cells;
        for (auto kind = take<XlsCellKind>(); kind != XlsCellKind::End; kind = take<XlsCellKind>()) {
            const int ownRow = take<quint16>();
            const int column = take<quint16>();
            if (column >= SpreadsheetTables::mostColumns || ownRow < row) {
                damagedSpreadsheet();
            }
            if (ownRow != row) {
                m_tables.setRow(row, std::exchange(cells, {}));
                row = ownRow;
                if (m_stop.stop_requested()) {
                    throw SpreadsheetProblem{makeFileError(FileErrorKind::Cancelled, {})};
                }
            }
            if (column >= cells.size()) {
                cells.resize(column + 1);
            }
            cells[column] = value(kind);
        }
        m_tables.setRow(row, std::move(cells));
    }

    QString value(XlsCellKind kind)
    {
        switch (kind) {
        case XlsCellKind::Text:
            return QString::fromUtf8(take<QByteArray>());
        case XlsCellKind::Number: {
            const auto number = take<double>();
            const auto style = take<quint16>();
            return spreadsheetNumber(number, m_formats.value(style), m_startsIn1904, m_region);
        }
        case XlsCellKind::Boolean:
            return take<bool>() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
        case XlsCellKind::Error:
            return errorText(take<quint8>());
        case XlsCellKind::End:
            break;
        }
        damagedSpreadsheet();
    }

    QDataStream m_in;
    const TableValueReader& m_region;
    const std::stop_token& m_stop;
    bool m_startsIn1904 = false;
    QStringList m_formats;
    SpreadsheetTables m_tables;
};

} // namespace

XlsChildProgram& XlsChildProgram::instance()
{
    static XlsChildProgram program;
    return program;
}

std::vector<TableSheet> xlsTables(const QString& path, const TableValueReader& region, const std::stop_token& stop)
{
    const QByteArray answer = answerOfChild(path, stop);
    std::vector<TableSheet> sheets = AnswerReader(answer, region, stop).run();
    if (sheets.empty()) {
        damagedSpreadsheet();
    }
    return sheets;
}

} // namespace chrono_compare
