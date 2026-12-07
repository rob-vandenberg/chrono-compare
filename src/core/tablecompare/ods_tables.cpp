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

#include "tablecompare/ods_tables.h"

#include "tablecompare/spreadsheet_tables.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// ods_tables.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

constexpr qsizetype longestCell = 1'000'000;

int countOf(const SpreadsheetXml& xml, QLatin1StringView name)
{
    bool isNumber = false;
    const int count = xml.attribute(name).toInt(&isNumber);
    return isNumber && count > 0 ? count : 1;
}

class OdsReader
{
public:
    std::vector<TableSheet> run(SpreadsheetPackage::Part& part)
    {
        SpreadsheetXml xml(part);
        while (xml.next()) {
            if (xml.isStart(QLatin1String("spreadsheet"))) {
                readSpreadsheet(xml);
            }
        }
        std::vector<TableSheet> sheets = m_tables.take();
        if (sheets.empty()) {
            damagedSpreadsheet();
        }
        return sheets;
    }

private:
    // What stands beside the sheets, such as the changes that are tracked, may hold tables that are none.
    void readSpreadsheet(SpreadsheetXml& xml)
    {
        while (xml.next() && !xml.isEnd(QLatin1String("spreadsheet"))) {
            if (xml.isStart(QLatin1String("table"))) {
                readTable(xml);
            } else if (xml.token() == QXmlStreamReader::StartElement) {
                xml.skipElement();
            }
        }
    }

    void readTable(SpreadsheetXml& xml)
    {
        m_tables.beginSheet(xml.attribute(QLatin1String("name")));
        m_row = 0;
        while (xml.next() && !xml.isEnd(QLatin1String("table"))) {
            if (xml.isStart(QLatin1String("table-row"))) {
                readRow(xml);
            } else if (xml.token() == QXmlStreamReader::StartElement
                       && !xml.isStart(QLatin1String("table-row-group"))
                       && !xml.isStart(QLatin1String("table-header-rows"))
                       && !xml.isStart(QLatin1String("table-rows"))) {
                xml.skipElement();
            }
        }
    }

    void readRow(SpreadsheetXml& xml)
    {
        const int times = countOf(xml, QLatin1String("number-rows-repeated"));
        QStringList cells;
        int column = 0;
        while (xml.next() && !xml.isEnd(QLatin1String("table-row"))) {
            const bool isCell = xml.isStart(QLatin1String("table-cell"));
            const bool isCovered = xml.isStart(QLatin1String("covered-table-cell"));
            if (!isCell && !isCovered) {
                if (xml.token() == QXmlStreamReader::StartElement) {
                    xml.skipElement();
                }
                continue;
            }
            const int count =
                std::min(countOf(xml, QLatin1String("number-columns-repeated")), SpreadsheetTables::mostColumns * 2);
            const QString value = readCell(xml);
            // A covered cell of merged cells shows nothing, whatever it holds.
            if (isCell && !value.isEmpty()) {
                if (column + count > SpreadsheetTables::mostColumns) {
                    tooLargeSpreadsheet();
                }
                cells.resize(column);
                cells.append(QStringList(count, value));
            }
            column = std::min(column + count, SpreadsheetTables::mostColumns);
        }
        m_tables.setRow(m_row, cells, cells.isEmpty() ? 1 : times);
        // Empty rows to the end of the sheet are usual, and more than there can be are not read further.
        m_row = int(std::min<qint64>(qint64(m_row) + times, SpreadsheetTables::mostRows));
    }

    // The text as it was shown when the file was saved, or the value without one. Until the end of the cell.
    QString readCell(SpreadsheetXml& xml)
    {
        const int own = xml.depth();
        QString text;
        bool hasText = false;
        QString value = xml.attribute(QLatin1String("string-value"));
        for (const char* name : {"boolean-value", "date-value", "time-value", "value"}) {
            if (value.isEmpty()) {
                value = xml.attribute(QLatin1String(name));
            }
        }
        int paragraphs = 0;
        bool inParagraph = false;
        while (xml.next() && !(xml.token() == QXmlStreamReader::EndElement && xml.depth() == own)) {
            if (xml.isStart(QLatin1String("p"))) {
                text += paragraphs++ > 0 ? QStringLiteral("\n") : QString();
                inParagraph = true;
                hasText = true;
            } else if (xml.isEnd(QLatin1String("p"))) {
                inParagraph = false;
            } else if (inParagraph && xml.token() == QXmlStreamReader::Characters) {
                addText(text, xml.text());
            } else if (inParagraph && xml.isStart(QLatin1String("s"))) {
                text += QString(std::min(countOf(xml, QLatin1String("c")), 32767), u' ');
            } else if (inParagraph && xml.isStart(QLatin1String("tab"))) {
                text += u'\t';
            } else if (inParagraph && xml.isStart(QLatin1String("line-break"))) {
                text += u'\n';
            } else if (xml.token() == QXmlStreamReader::StartElement && !xml.isStart(QLatin1String("span"))
                       && !xml.isStart(QLatin1String("a"))) {
                // Notes, pictures and what else lies on a cell.
                xml.skipElement();
            }
            if (text.size() > longestCell) {
                tooLargeSpreadsheet();
            }
        }
        return hasText ? text : value;
    }

    // Line breaks and spaces in a row are one space here; others have their own elements.
    static void addText(QString& text, QStringView more)
    {
        for (const QChar character : more) {
            const bool isSpace = character == u' ' || character == u'\n' || character == u'\r' || character == u'\t';
            if (!isSpace) {
                text += character;
            } else if (!text.isEmpty() && text.back() != u' ' && text.back() != u'\n') {
                text += u' ';
            }
        }
    }

    SpreadsheetTables m_tables;
    int m_row = 0;
};

} // namespace

std::vector<TableSheet> odsTables(SpreadsheetPackage& package)
{
    std::vector<TableSheet> sheets;
    package.visit([](const QString& name) { return name == u"content.xml"; },
                  [&sheets](SpreadsheetPackage::Part& part) { sheets = OdsReader().run(part); }, 0, 100);
    if (sheets.empty()) {
        damagedSpreadsheet();
    }
    return sheets;
}

} // namespace chrono_compare
