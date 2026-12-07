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

#include "formats/format_line_weight.h"
#include "formats/grammar.h"

#include <QList>
#include <QString>

// --- Version ------------------------------------------------------------
// file_format.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Spreadsheets
// v0.2.27: Tables of HTML pages
// v0.0.6: Initial release

namespace chrono_compare {

enum class FileFormatKind { Text, Table, Hex, Picture, Media, External };

// What is done with a file before it is compared and after it is edited. In
// the command lines %s is the source file, %t the target file and %o the
// original file.
struct FormatConversion
{
    enum class Method { None, ExternalProgram };
    Method method = Method::None;
    QString loading;
    bool disableEditing = false;
    QString saving;

    bool operator==(const FormatConversion& other) const = default;
};

// Text and table formats: how the characters of a file are read.
struct FormatEncoding
{
    QString encoding; // empty: detected
    bool controlZIsEndOfFile = false;

    bool operator==(const FormatEncoding& other) const = default;
};

struct TextFormatSettings
{
    int charactersPerLineLimit = 4096;
    bool trimTrailingWhitespace = false;
    bool leadingSpacesToTabs = false;
    Grammar grammar;
    QList<FormatLineWeight> lineWeights;
    bool insertSpaces = false;
    int tabStop = 4;
    bool linesAreIndependent = false;
    bool columnBasedData = false;

    bool operator==(const TextFormatSettings& other) const = default;
};

struct TableFormatSettings
{
    enum class Type { Delimited, Fixed, Html, Spreadsheet };
    enum class FirstLine { Detect, Data, ColumnNames };
    bool detectType = true;
    Type type = Type::Delimited;
    QString delimiters = QStringLiteral(","); // each character is one
    QString textQualifier = QStringLiteral("\"");
    bool consecutiveDelimitersAsOne = false;
    bool surroundingWhitespaceIsDelimiter = true;
    QString columnWidths; // Fixed; separated by semicolons
    FirstLine firstLine = FirstLine::Detect;
    bool useSystemRegion = true;
    QString decimalSeparator = QStringLiteral(".");
    QString thousandsSeparator = QStringLiteral(",");
    enum class DateOrder { MonthDayYear, DayMonthYear, YearMonthDay };
    DateOrder dateOrder = DateOrder::MonthDayYear;
    QString dateSeparator = QStringLiteral("/");

    bool operator==(const TableFormatSettings& other) const = default;
};

// Another program that compares or merges. Its exit code: 0 the same, 1 different.
struct ExternalFormatSettings
{
    QString quickCompare;
    QString compareView;
    QString quickMerge;
    QString mergeView;

    bool operator==(const ExternalFormatSettings& other) const = default;
};

// How one kind of file is handled. Only the settings of its kind are used.
struct FileFormat
{
    QString id; // never changes; what sessions remember
    QString name;
    FileFormatKind kind = FileFormatKind::Text;
    QString mask; // file masks separated by semicolons; empty: only picked by hand
    QString description;
    bool enabled = true;
    // The "Everything Else" formats: at the end of the list, always enabled, not removable.
    bool isFallback = false;

    FormatConversion conversion;
    FormatEncoding encoding;
    TextFormatSettings text;
    TableFormatSettings table;
    ExternalFormatSettings external;

    bool operator==(const FileFormat& other) const = default;
};

QString newFileFormatId();

} // namespace chrono_compare
