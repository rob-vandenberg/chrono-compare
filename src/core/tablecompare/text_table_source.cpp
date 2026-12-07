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

#include "tablecompare/text_table_source.h"

#include "tablecompare/html_tables.h"
#include "tablecompare/table_detection.h"
#include "textcompare/text_side_file.h"

#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// text_table_source.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Text under the name of a spreadsheet
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr size_t linesOfBeginning = 100;

QString translated(const char* text)
{
    return QCoreApplication::translate("chrono_compare::TableSource", text);
}

bool holdsHtml(const TableFormatSettings& settings, const TextLines& lines)
{
    if (!settings.detectType) {
        return settings.type == TableFormatSettings::Type::Html;
    }
    QString beginning;
    for (size_t i = 0; i < lines.size() && i < linesOfBeginning; ++i) {
        beginning += lines[i].text.left(1000) + QLatin1Char('\n');
    }
    beginning = beginning.trimmed();
    return beginning.startsWith(QLatin1Char('<'))
        && (beginning.contains(QLatin1String("<html"), Qt::CaseInsensitive)
            || beginning.contains(QLatin1String("<!doctype html"), Qt::CaseInsensitive)
            || beginning.contains(QLatin1String("<table"), Qt::CaseInsensitive));
}

void readTables(TableContent& content, TextLines lines, const FileFormat& format, const std::stop_token& stop)
{
    TableFormatSettings settings = format.table;
    if (settings.type == TableFormatSettings::Type::Spreadsheet && !settings.detectType) {
        // Text under the name of a spreadsheet, such as a web page named .xls.
        settings.detectType = true;
        content.canBeSaved = false;
    }
    if (holdsHtml(settings, lines)) {
        QString text;
        for (TextLine& line : lines) {
            text += line.text + lineEndingText(line.ending);
            line.text = QString();
        }
        content.sheets = htmlTables(text, settings.firstLine, stop);
        content.canBeSaved = false;
        if (content.sheets.empty() && !stop.stop_requested()) {
            content.error = {FileErrorKind::Other, {},
                             translated(QT_TRANSLATE_NOOP("chrono_compare::TableSource",
                                                          "There are no tables in this file."))};
        }
        return;
    }
    content.newLineEnding = dominantLineEnding(lines);
    TableSheet sheet;
    sheet.syntax = tableSyntaxFor(settings, lines);
    sheet.rows = rowsOfLines(std::move(lines), sheet.syntax, stop);
    sheet.headerRows = firstRowHoldsNames(settings, sheet, TableValueReader(settings)) ? 1 : 0;
    content.sheets.push_back(std::move(sheet));
}

} // namespace

TableContent TextTableSource::read(const TableReadRequest& request, std::stop_token stop,
                                   const std::function<void(qint64, qint64)>& progress) const
{
    TableContent content;
    FileFormat format = request.format;
    // A cut line would end up in two rows.
    format.text.charactersPerLineLimit = 0;
    TextSideFile file =
        loadTextSide({.path = request.path, .format = format, .encoding = request.encoding}, stop, progress);
    content.error = file.error;
    content.exists = file.exists;
    content.canBeSaved = file.canBeSaved;
    content.stamp = file.stamp;
    content.encoding = file.text.encoding;
    if (!file.exists && !request.encoding.isEmpty()) {
        content.encoding = {normalizedEncodingName(request.encoding), false};
    }
    content.encodingWhenRead = content.encoding.name;
    content.textAfterEnd = file.text.textAfterEnd;
    if (content.error.ok() && file.text.looksBinary) {
        content.error = {FileErrorKind::Other, request.path,
                         translated(QT_TRANSLATE_NOOP("chrono_compare::TableSource",
                                                      "This is not a text file, so it holds no table."))};
    }
    if (content.error.ok()) {
        readTables(content, std::move(file.text.lines), request.format, stop);
        if (stop.stop_requested()) {
            content.error = makeFileError(FileErrorKind::Cancelled, request.path);
        }
    }
    if (!content.error.ok()) {
        content.error.path = request.path;
        content.sheets.clear();
    }
    return content;
}

TextSaveResult TextTableSource::save(const QString& path, const TableReadRequest& request, const TableContent&,
                                     const TableSheets& sheets, const TextSaveOptions& options,
                                     std::stop_token stop) const
{
    TextLines lines;
    for (const auto& sheet : sheets) {
        lines.reserve(lines.size() + sheet->rows.size());
        for (const TableRow& row : sheet->rows) {
            lines.push_back({row.text, row.ending});
        }
    }
    return saveTextSide(path, request.format, lines, options, stop);
}

TableContent tableContentOfText(const QString& text, const FileFormat& format)
{
    TableContent content;
    LineSplitter splitter(0, false);
    splitter.feed(text);
    splitter.finish();
    readTables(content, splitter.takeLines(), format, {});
    if (!content.error.ok()) {
        content.sheets.clear();
    }
    content.encodingWhenRead = content.encoding.name;
    return content;
}

} // namespace chrono_compare
