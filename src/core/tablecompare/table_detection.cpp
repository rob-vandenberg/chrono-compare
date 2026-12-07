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

#include "tablecompare/table_detection.h"

#include <QHash>
#include <QSet>

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_detection.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr size_t sampledLines = 300;
constexpr int sampledRows = 50;
constexpr double consistent = 0.8; // the part of the rows that has to have as many cells as most have
constexpr int largestWidth = 100000;

std::vector<int> widthsOf(const QString& text)
{
    std::vector<int> widths;
    const QStringList parts = text.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString& part : parts) {
        if (const int width = part.trimmed().toInt(); width > 0) {
            widths.push_back(std::min(width, largestWidth));
        }
    }
    return widths;
}

TextLines sampleOf(const TextLines& lines)
{
    TextLines sample;
    for (const TextLine& line : lines) {
        if (!line.text.trimmed().isEmpty()) {
            sample.push_back(line);
        }
        if (sample.size() >= sampledLines) {
            break;
        }
    }
    return sample;
}

struct Candidate
{
    TableRecordSyntax syntax{};
    size_t rows = 0;
    int cells = 1; // that most rows have
    double part = 0;
};

Candidate judge(const TableRecordSyntax& syntax, const TextLines& sample)
{
    Candidate candidate{syntax};
    QHash<int, int> counts;
    const std::vector<TableRow> rows = rowsOfLines(sample, syntax);
    for (const TableRow& row : rows) {
        ++counts[int(syntax.fields(row.text).size())];
    }
    int most = 0;
    for (auto count = counts.constBegin(); count != counts.constEnd(); ++count) {
        if (count.value() > most || (count.value() == most && count.key() > candidate.cells)) {
            most = count.value();
            candidate.cells = count.key();
        }
    }
    candidate.rows = rows.size();
    candidate.part = rows.empty() ? 0 : double(most) / double(rows.size());
    return candidate;
}

// Columns that are blank in every line stand between the cells.
std::vector<int> detectedWidths(const TextLines& sample)
{
    constexpr size_t fewestLines = 3;
    if (sample.size() < fewestLines) {
        return {};
    }
    qsizetype longest = 0;
    for (const TextLine& line : sample) {
        if (line.text.contains(QLatin1Char('\t'))) {
            return {};
        }
        longest = std::max(longest, line.text.size());
    }
    std::vector<bool> used(size_t(std::min<qsizetype>(longest, largestWidth)), false);
    for (const TextLine& line : sample) {
        for (size_t i = 0; i < used.size() && i < size_t(line.text.size()); ++i) {
            used[i] = used[i] || !line.text.at(qsizetype(i)).isSpace();
        }
    }
    std::vector<int> widths;
    size_t start = 0;
    for (size_t i = 1; i < used.size(); ++i) {
        if (used[i] && !used[i - 1] && std::find(used.begin() + qsizetype(start), used.begin() + qsizetype(i), true)
                != used.begin() + qsizetype(i)) {
            widths.push_back(int(i - start));
            start = i;
        }
    }
    return widths;
}

TableRecordSyntax syntaxOf(const TableFormatSettings& settings, const QString& delimiters)
{
    TableRecordSyntax syntax;
    syntax.delimiters = delimiters;
    syntax.qualifier = settings.textQualifier.isEmpty() ? QChar() : settings.textQualifier.front();
    syntax.consecutiveAsOne = settings.consecutiveDelimitersAsOne;
    syntax.trims = settings.surroundingWhitespaceIsDelimiter;
    return syntax;
}

} // namespace

TableRecordSyntax tableSyntaxFor(const TableFormatSettings& settings, const TextLines& lines)
{
    const TableRecordSyntax own = syntaxOf(settings, settings.delimiters);
    if (!settings.detectType) {
        if (settings.type == TableFormatSettings::Type::Fixed) {
            TableRecordSyntax fixed;
            fixed.kind = TableRecordSyntax::Kind::Fixed;
            fixed.widths = widthsOf(settings.columnWidths);
            return fixed;
        }
        return own;
    }
    const TextLines sample = sampleOf(lines);
    std::vector<Candidate> found;
    QStringList tried{QStringLiteral("\t"), QStringLiteral(";"), QStringLiteral("|"), QStringLiteral(",")};
    if (!settings.delimiters.isEmpty() && !tried.contains(settings.delimiters)) {
        tried.append(settings.delimiters);
    }
    for (const QString& delimiters : std::as_const(tried)) {
        const Candidate candidate = judge(syntaxOf(settings, delimiters), sample);
        if (candidate.cells > 1 && candidate.part >= consistent) {
            found.push_back(candidate);
        }
    }
    if (found.empty()) {
        std::vector<int> widths = detectedWidths(sample);
        if (!widths.empty()) {
            TableRecordSyntax fixed;
            fixed.kind = TableRecordSyntax::Kind::Fixed;
            fixed.widths = std::move(widths);
            return fixed;
        }
        return own;
    }
    // Of those that cut the rows equally well the first one, because a comma is often part of a number or
    // a text; a single row says little, so there the most cells decide.
    constexpr size_t tellingRows = 3;
    const auto best = std::ranges::max_element(found, [](const Candidate& one, const Candidate& other) {
        if (one.rows < tellingRows) {
            return one.cells < other.cells;
        }
        return one.part < other.part;
    });
    return best->syntax;
}

bool firstRowHoldsNames(const TableFormatSettings& settings, const TableSheet& sheet, const TableValueReader& reader)
{
    if (settings.firstLine != TableFormatSettings::FirstLine::Detect) {
        return settings.firstLine == TableFormatSettings::FirstLine::ColumnNames && !sheet.rows.empty();
    }
    if (sheet.rows.size() < 2) {
        return false;
    }
    const QStringList names = sheet.cells(0);
    QSet<QString> different;
    for (const QString& name : names) {
        // A name is a text, and no other column has it.
        if (name.isEmpty() || reader.number(name) || reader.date(name) || different.contains(name)) {
            return false;
        }
        different.insert(name);
    }
    const int last = std::min(int(sheet.rows.size()) - 1, sampledRows);
    for (int column = 0; column < names.size(); ++column) {
        int filled = 0;
        int values = 0;
        for (int row = 1; row <= last; ++row) {
            const QString cell = sheet.cells(row).value(column);
            filled += cell.isEmpty() ? 0 : 1;
            values += reader.number(cell) || reader.date(cell) ? 1 : 0;
        }
        if (filled > 0 && values == filled) {
            return true;
        }
    }
    return false;
}

} // namespace chrono_compare
