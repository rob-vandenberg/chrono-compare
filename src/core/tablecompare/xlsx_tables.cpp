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

#include "tablecompare/xlsx_tables.h"

#include "tablecompare/spreadsheet_number_format.h"
#include "tablecompare/spreadsheet_tables.h"

#include <QHash>
#include <QSet>

#include <algorithm>

// --- Version ------------------------------------------------------------
// xlsx_tables.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 largestSmallPart = qint64(16) * 1024 * 1024;
constexpr qint64 mostSharedCharacters = qint64(256) * 1024 * 1024;
constexpr size_t mostStyles = 100'000;
constexpr qint64 longestCell = 1'000'000; // a spreadsheet writes 32,767

struct Relation
{
    QString type{};
    QString part{};
};

// "../a/b.xml" in "xl/worksheets/sheet1.xml" is "xl/a/b.xml".
QString partAt(const QString& target, const QString& source)
{
    const QString path = target.toLower().replace(u'\\', u'/');
    QStringList folders = path.startsWith(u'/') ? QStringList() : source.split(u'/').mid(0, source.count(u'/'));
    for (const QString& piece : path.split(u'/', Qt::SkipEmptyParts)) {
        if (piece == u"..") {
            if (!folders.isEmpty()) {
                folders.removeLast();
            }
        } else if (piece != u".") {
            folders.append(piece);
        }
    }
    return folders.join(u'/');
}

QHash<QString, Relation> relationsOf(const QByteArray& relationships, const QString& source)
{
    QHash<QString, Relation> relations;
    QXmlStreamReader xml(relationships);
    while (!xml.atEnd()) {
        if (xml.readNext() == QXmlStreamReader::DTD) {
            damagedSpreadsheet();
        }
        if (xml.isStartElement() && xml.name() == u"Relationship"
            && xml.attributes().value(QLatin1String("TargetMode")) != u"External") {
            relations.insert(xml.attributes().value(QLatin1String("Id")).toString(),
                             {xml.attributes().value(QLatin1String("Type")).toString(),
                              partAt(xml.attributes().value(QLatin1String("Target")).toString(), source)});
        }
    }
    if (xml.hasError()) {
        damagedSpreadsheet();
    }
    return relations;
}

QString relationsPartOf(const QString& part)
{
    const qsizetype stroke = part.lastIndexOf(u'/');
    return part.left(stroke + 1) + QStringLiteral("_rels/") + part.mid(stroke + 1) + QStringLiteral(".rels");
}

// _x000D_ is the way a character is written that XML does not have.
QString decoded(const QString& text)
{
    if (!text.contains(QLatin1String("_x"))) {
        return text;
    }
    QString result;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i) == u'_' && i + 6 < text.size() && text.at(i + 1) == u'x' && text.at(i + 6) == u'_') {
            bool isCode = false;
            const ushort code = QStringView(text).mid(i + 2, 4).toUShort(&isCode, 16);
            if (isCode) {
                result += code == 0 ? QString() : QString(QChar(code));
                i += 6;
                continue;
            }
        }
        result += text.at(i);
    }
    return result;
}

// Reads a text with its pieces of different looks, until the element around them ends.
QString textUntil(SpreadsheetXml& xml, QLatin1StringView end)
{
    QString text;
    bool inText = false;
    while (xml.next() && !xml.isEnd(end)) {
        if (xml.isStart(QLatin1String("rPh"))) {
            xml.skipElement(); // how it is pronounced
        } else if (xml.isStart(QLatin1String("t"))) {
            inText = true;
        } else if (xml.isEnd(QLatin1String("t"))) {
            inText = false;
        } else if (inText && xml.token() == QXmlStreamReader::Characters) {
            text += xml.text();
            if (text.size() > longestCell) {
                tooLargeSpreadsheet();
            }
        }
    }
    return decoded(text);
}

class XlsxReader
{
public:
    XlsxReader(SpreadsheetPackage& package, const TableValueReader& region) : m_package(package), m_region(region) {}

    std::vector<TableSheet> run(const QString& workbook)
    {
        readWorkbook(workbook);
        m_package.visit(
            [this](const QString& name) { return name == m_stringsPart || name == m_stylesPart; },
            [this](SpreadsheetPackage::Part& part) {
                part.name() == m_stringsPart ? readStrings(part) : readStyles(part);
            },
            10, 40);
        // The sheets come in the order of the file, not in that of the tabs.
        m_package.visit([this](const QString& name) { return m_sheetParts.contains(name); },
                        [this](SpreadsheetPackage::Part& part) { readSheet(part); }, 40, 100);
        std::vector<TableSheet> read = m_tables.take();
        std::vector<TableSheet> result;
        for (const Sheet& sheet : m_sheets) {
            const auto found = std::ranges::find(read, sheet.part, &TableSheet::name);
            if (found == read.end()) {
                damagedSpreadsheet();
            }
            result.push_back(std::move(*found));
            result.back().name = sheet.name;
            found->name.clear();
        }
        return result;
    }

private:
    struct Sheet
    {
        QString name{};
        QString part{};
    };

    void readWorkbook(const QString& workbook)
    {
        QByteArray relationships;
        std::vector<std::pair<QString, QString>> sheets; // name, relation
        m_package.visit(
            [&](const QString& name) { return name == workbook || name == relationsPartOf(workbook); },
            [&](SpreadsheetPackage::Part& part) {
                if (part.name() != workbook) {
                    relationships = part.readAll(largestSmallPart);
                    return;
                }
                SpreadsheetXml xml(part);
                while (xml.next()) {
                    if (xml.isStart(QLatin1String("sheet"))) {
                        sheets.emplace_back(xml.attribute(QLatin1String("name")), xml.attribute(QLatin1String("id")));
                        if (sheets.size() > SpreadsheetTables::mostSheets) {
                            tooLargeSpreadsheet();
                        }
                    } else if (xml.isStart(QLatin1String("workbookPr"))) {
                        const QString value = xml.attribute(QLatin1String("date1904"));
                        m_startsIn1904 = value == u"1" || value == u"true" || value == u"on";
                    }
                }
            },
            0, 10);
        const QHash<QString, Relation> relations = relationsOf(relationships, workbook);
        for (const Relation& relation : relations) {
            if (relation.type.endsWith(QLatin1String("/sharedStrings"))) {
                m_stringsPart = relation.part;
            } else if (relation.type.endsWith(QLatin1String("/styles"))) {
                m_stylesPart = relation.part;
            }
        }
        for (const auto& [name, id] : sheets) {
            const Relation relation = relations.value(id);
            // A chart may be a sheet too, but it has no cells.
            if (relation.type.endsWith(QLatin1String("/worksheet")) && !m_sheetParts.contains(relation.part)) {
                m_sheetParts.insert(relation.part);
                m_sheets.push_back({name, relation.part});
            }
        }
        if (m_sheets.empty()) {
            damagedSpreadsheet();
        }
    }

    void readStrings(SpreadsheetPackage::Part& part)
    {
        SpreadsheetXml xml(part);
        qint64 characters = 0;
        while (xml.next()) {
            if (xml.isStart(QLatin1String("si"))) {
                m_strings.push_back(textUntil(xml, QLatin1String("si")));
                characters += m_strings.back().size() + 16;
                if (characters > mostSharedCharacters) {
                    tooLargeSpreadsheet();
                }
            }
        }
    }

    void readStyles(SpreadsheetPackage::Part& part)
    {
        SpreadsheetXml xml(part);
        QHash<int, QString> codes;
        bool inCells = false;
        while (xml.next()) {
            if (xml.isStart(QLatin1String("numFmt"))) {
                if (codes.size() < qsizetype(mostStyles)) {
                    codes.insert(xml.attribute(QLatin1String("numFmtId")).toInt(),
                                 xml.attribute(QLatin1String("formatCode")));
                }
            } else if (xml.isStart(QLatin1String("cellXfs"))) {
                inCells = true;
            } else if (xml.isEnd(QLatin1String("cellXfs"))) {
                inCells = false;
            } else if (inCells && xml.isStart(QLatin1String("xf")) && m_formats.size() < mostStyles) {
                const int number = xml.attribute(QLatin1String("numFmtId")).toInt();
                const auto own = codes.constFind(number);
                m_formats.push_back(own == codes.cend() ? builtInNumberFormat(number, m_region) : *own);
            }
        }
    }

    // "AB12": the column is 27, the row 11.
    static bool placeOf(const QString& reference, int& row, int& column)
    {
        qsizetype i = 0;
        int letters = 0;
        for (; i < reference.size() && i < 4 && reference.at(i).toUpper() >= u'A' && reference.at(i).toUpper() <= u'Z';
             ++i) {
            letters = letters * 26 + (reference.at(i).toUpper().unicode() - u'A' + 1);
        }
        bool isNumber = false;
        const int number = QStringView(reference).mid(i).toInt(&isNumber);
        if (i == 0 || !isNumber || number < 1) {
            return false;
        }
        if (letters > SpreadsheetTables::mostColumns || number > SpreadsheetTables::mostRows) {
            tooLargeSpreadsheet();
        }
        row = number - 1;
        column = letters - 1;
        return true;
    }

    QString shown(const QString& type, const QString& value, const QString& style) const
    {
        if (value.isEmpty() || type == u"str" || type == u"e") {
            return decoded(value);
        }
        if (type == u"s") {
            bool isNumber = false;
            const size_t number = value.trimmed().toUInt(&isNumber);
            if (!isNumber || number >= m_strings.size()) {
                damagedSpreadsheet();
            }
            return m_strings[number];
        }
        if (type == u"b") {
            return value.trimmed() == u"1" || value.trimmed() == u"true" ? QStringLiteral("TRUE")
                                                                         : QStringLiteral("FALSE");
        }
        bool isNumber = false;
        double number = value.trimmed().toDouble(&isNumber);
        if (type == u"d") {
            const std::optional<double> date = spreadsheetDateNumber(value.trimmed(), m_startsIn1904);
            isNumber = date.has_value();
            number = date.value_or(0);
        }
        if (!isNumber) {
            return value;
        }
        const size_t format = style.toUInt();
        return spreadsheetNumber(number, format < m_formats.size() ? m_formats[format] : QString(), m_startsIn1904,
                                 m_region);
    }

    void readSheet(SpreadsheetPackage::Part& part)
    {
        m_tables.beginSheet(part.name()); // the name of the tab comes later
        SpreadsheetXml xml(part);
        int row = -1;
        int column = -1;
        QStringList cells;
        while (xml.next()) {
            if (xml.isStart(QLatin1String("row"))) {
                bool isNumber = false;
                const int number = xml.attribute(QLatin1String("r")).toInt(&isNumber);
                row = isNumber ? number - 1 : row + 1;
                column = -1;
                cells.clear();
                if (row < 0 || row >= SpreadsheetTables::mostRows) {
                    tooLargeSpreadsheet();
                }
            } else if (row >= 0 && xml.isStart(QLatin1String("c"))) {
                int ownRow = row;
                if (!placeOf(xml.attribute(QLatin1String("r")), ownRow, column)) {
                    ++column;
                }
                if (column >= SpreadsheetTables::mostColumns) {
                    tooLargeSpreadsheet();
                }
                const QString value = readCell(xml);
                if (!value.isEmpty()) {
                    if (column >= cells.size()) {
                        cells.resize(column + 1);
                    }
                    cells[column] = value;
                }
            } else if (xml.isEnd(QLatin1String("row"))) {
                m_tables.setRow(row, std::move(cells));
                cells = QStringList();
            } else if (xml.isEnd(QLatin1String("sheetData"))) {
                return;
            }
        }
    }

    // Until the end of the cell.
    QString readCell(SpreadsheetXml& xml)
    {
        const QString type = xml.attribute(QLatin1String("t"));
        const QString style = xml.attribute(QLatin1String("s"));
        QString value;
        QString text;
        bool inValue = false;
        while (xml.next() && !xml.isEnd(QLatin1String("c"))) {
            if (xml.isStart(QLatin1String("is"))) {
                text = textUntil(xml, QLatin1String("is"));
            } else if (xml.isStart(QLatin1String("v"))) {
                inValue = true;
            } else if (xml.isEnd(QLatin1String("v"))) {
                inValue = false;
            } else if (xml.isStart(QLatin1String("f")) || xml.isStart(QLatin1String("extLst"))) {
                xml.skipElement();
            } else if (inValue && xml.token() == QXmlStreamReader::Characters) {
                value += xml.text();
                if (value.size() > longestCell) {
                    tooLargeSpreadsheet();
                }
            }
        }
        return type == u"inlineStr" ? text : shown(type, value, style);
    }

    SpreadsheetPackage& m_package;
    const TableValueReader& m_region;
    std::vector<Sheet> m_sheets;
    QSet<QString> m_sheetParts;
    QString m_stringsPart;
    QString m_stylesPart;
    bool m_startsIn1904 = false;
    std::vector<QString> m_strings;
    std::vector<QString> m_formats;
    SpreadsheetTables m_tables;
};

} // namespace

QString relatedPart(const QByteArray& relationships, QLatin1StringView typeEnd, const QString& source)
{
    for (const Relation& relation : relationsOf(relationships, source)) {
        if (relation.type.endsWith(typeEnd)) {
            return relation.part;
        }
    }
    return {};
}

std::vector<TableSheet> xlsxTables(SpreadsheetPackage& package, const QString& workbook, const TableValueReader& region)
{
    return XlsxReader(package, region).run(workbook);
}

} // namespace chrono_compare
