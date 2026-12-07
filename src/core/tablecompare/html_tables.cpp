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

#include "tablecompare/html_tables.h"

#include <QCoreApplication>
#include <QHash>

#include <algorithm>

// --- Version ------------------------------------------------------------
// html_tables.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr QChar cellSeparator(u'\x1f');
constexpr int largestSpan = 1000;
constexpr qsizetype widestRow = 20000;
constexpr qsizetype longestEntity = 32;
constexpr size_t deepestTable = 200;
constexpr size_t mostSpannedCells = 1000000; // of one table

const QHash<QString, char16_t>& entities()
{
    static const QHash<QString, char16_t> all{
        {QStringLiteral("amp"), u'&'},       {QStringLiteral("lt"), u'<'},        {QStringLiteral("gt"), u'>'},
        {QStringLiteral("quot"), u'"'},      {QStringLiteral("apos"), u'\''},     {QStringLiteral("nbsp"), u' '},
        {QStringLiteral("copy"), 0x00A9},    {QStringLiteral("reg"), 0x00AE},     {QStringLiteral("trade"), 0x2122},
        {QStringLiteral("deg"), 0x00B0},     {QStringLiteral("plusmn"), 0x00B1},  {QStringLiteral("micro"), 0x00B5},
        {QStringLiteral("middot"), 0x00B7},  {QStringLiteral("times"), 0x00D7},   {QStringLiteral("divide"), 0x00F7},
        {QStringLiteral("euro"), 0x20AC},    {QStringLiteral("pound"), 0x00A3},   {QStringLiteral("yen"), 0x00A5},
        {QStringLiteral("cent"), 0x00A2},    {QStringLiteral("sect"), 0x00A7},    {QStringLiteral("para"), 0x00B6},
        {QStringLiteral("laquo"), 0x00AB},   {QStringLiteral("raquo"), 0x00BB},   {QStringLiteral("ndash"), 0x2013},
        {QStringLiteral("mdash"), 0x2014},   {QStringLiteral("lsquo"), 0x2018},   {QStringLiteral("rsquo"), 0x2019},
        {QStringLiteral("ldquo"), 0x201C},   {QStringLiteral("rdquo"), 0x201D},   {QStringLiteral("bull"), 0x2022},
        {QStringLiteral("hellip"), 0x2026},  {QStringLiteral("minus"), 0x2212},   {QStringLiteral("larr"), 0x2190},
        {QStringLiteral("rarr"), 0x2192},    {QStringLiteral("frac12"), 0x00BD},  {QStringLiteral("frac14"), 0x00BC},
        {QStringLiteral("agrave"), 0x00E0},  {QStringLiteral("aacute"), 0x00E1},  {QStringLiteral("acirc"), 0x00E2},
        {QStringLiteral("auml"), 0x00E4},    {QStringLiteral("ccedil"), 0x00E7},  {QStringLiteral("egrave"), 0x00E8},
        {QStringLiteral("eacute"), 0x00E9},  {QStringLiteral("ecirc"), 0x00EA},   {QStringLiteral("euml"), 0x00EB},
        {QStringLiteral("iacute"), 0x00ED},  {QStringLiteral("iuml"), 0x00EF},    {QStringLiteral("ntilde"), 0x00F1},
        {QStringLiteral("oacute"), 0x00F3},  {QStringLiteral("ocirc"), 0x00F4},   {QStringLiteral("ouml"), 0x00F6},
        {QStringLiteral("oslash"), 0x00F8},  {QStringLiteral("uacute"), 0x00FA},  {QStringLiteral("uuml"), 0x00FC},
        {QStringLiteral("szlig"), 0x00DF},   {QStringLiteral("Auml"), 0x00C4},    {QStringLiteral("Eacute"), 0x00C9},
        {QStringLiteral("Ouml"), 0x00D6},    {QStringLiteral("Uuml"), 0x00DC},    {QStringLiteral("aring"), 0x00E5}};
    return all;
}

// What an entity at the start of the text stands for, and how long it is written.
std::pair<QString, qsizetype> entityAt(QStringView text)
{
    const qsizetype end = text.left(longestEntity).indexOf(u';');
    if (end < 2) {
        return {QStringLiteral("&"), 1};
    }
    const QStringView name = text.mid(1, end - 1);
    if (name.at(0) == u'#') {
        const bool isHex = name.size() > 1 && name.at(1).toLower() == u'x';
        bool ok = false;
        const uint code = isHex ? name.mid(2).toUInt(&ok, 16) : name.mid(1).toUInt(&ok);
        if (ok && code > 0 && code <= 0x10FFFF && !QChar::isSurrogate(code)) {
            return {QString::fromUcs4(reinterpret_cast<const char32_t*>(&code), 1), end + 1};
        }
    } else if (const auto known = entities().constFind(name.toString()); known != entities().constEnd()) {
        return {QString(QChar(*known)), end + 1};
    }
    return {QStringLiteral("&"), 1};
}

struct Tag
{
    QString name{}; // in small letters
    bool isEnd = false;
    QStringView attributes{};
};

int spanOf(const Tag& tag, const QString& name)
{
    qsizetype place = tag.attributes.indexOf(name, 0, Qt::CaseInsensitive);
    if (place < 0) {
        return 1;
    }
    QStringView rest = tag.attributes.mid(place + name.size()).trimmed();
    if (!rest.startsWith(u'=')) {
        return 1;
    }
    rest = rest.mid(1).trimmed();
    if (rest.startsWith(u'"') || rest.startsWith(u'\'')) {
        rest = rest.mid(1);
    }
    qsizetype length = 0;
    while (length < rest.size() && length < 6 && rest.at(length).isDigit()) {
        ++length;
    }
    return std::clamp(rest.left(length).toInt(), 1, largestSpan);
}

class HtmlReader
{
public:
    HtmlReader(const QString& text, TableFormatSettings::FirstLine firstLine, const std::stop_token& stop)
        : m_text(text)
        , m_firstLine(firstLine)
        , m_stop(stop)
    {
    }

    std::vector<TableSheet> run()
    {
        while (m_place < m_text.size()) {
            if ((++m_steps & 4095) == 0 && m_stop.stop_requested()) {
                return {};
            }
            const QChar character = m_text.at(m_place);
            if (character == u'<') {
                readMarkup();
            } else if (character == u'&') {
                const auto [text, length] = entityAt(m_text.mid(m_place));
                addText(text);
                m_place += length;
            } else {
                qsizetype end = m_place;
                while (end < m_text.size() && m_text.at(end) != u'<' && m_text.at(end) != u'&') {
                    ++end;
                }
                addText(m_text.mid(m_place, end - m_place));
                m_place = end;
            }
        }
        while (!m_open.empty()) {
            endTable();
        }
        return sheets();
    }

private:
    struct Table
    {
        size_t number = 0;
        QString caption{};
        std::vector<QStringList> rows{};
        bool firstRowIsHeader = false;
        bool inRow = false;
        bool inCell = false;
        bool inCaption = false;
        bool rowIsHeader = true;
        QStringList row{};
        QString cell{};
        int columnSpan = 1;
        int rowSpan = 1;
        QHash<qsizetype, int> blocked{}; // columns a cell above reaches into, for how many rows
        size_t spanned = 0;
    };

    void readMarkup()
    {
        if (m_text.mid(m_place, 4) == u"<!--") {
            const qsizetype end = m_text.indexOf(u"-->", m_place + 4);
            m_place = end < 0 ? m_text.size() : end + 3;
            return;
        }
        const qsizetype start = m_place + 1;
        const bool isTag = start < m_text.size()
            && (m_text.at(start).isLetter() || m_text.at(start) == u'/' || m_text.at(start) == u'!'
                || m_text.at(start) == u'?');
        if (!isTag) {
            addText(u"<");
            ++m_place;
            return;
        }
        qsizetype end = start;
        QChar quote;
        while (end < m_text.size() && (!quote.isNull() || m_text.at(end) != u'>')) {
            const QChar character = m_text.at(end);
            if (!quote.isNull()) {
                quote = character == quote ? QChar() : quote;
            } else if (character == u'"' || character == u'\'') {
                quote = character;
            }
            ++end;
        }
        if (end >= m_text.size() && !quote.isNull()) {
            // A quote without its end: the tag ends at its first bracket.
            end = m_text.indexOf(u'>', start);
            end = end < 0 ? m_text.size() : end;
        }
        Tag tag;
        tag.isEnd = m_text.at(start) == u'/';
        qsizetype nameEnd = start + (tag.isEnd ? 1 : 0);
        while (nameEnd < end && m_text.at(nameEnd).isLetterOrNumber()) {
            ++nameEnd;
        }
        const qsizetype nameStart = start + (tag.isEnd ? 1 : 0);
        tag.name = m_text.mid(nameStart, nameEnd - nameStart).toString().toLower();
        tag.attributes = m_text.mid(nameEnd, end - nameEnd);
        m_place = std::min(end + 1, m_text.size());
        if (!tag.isEnd && (tag.name == u"script" || tag.name == u"style")) {
            const qsizetype close = m_text.indexOf(QString(QStringLiteral("</") + tag.name), m_place, Qt::CaseInsensitive);
            m_place = close < 0 ? m_text.size() : close;
            return;
        }
        use(tag);
    }

    void use(const Tag& tag)
    {
        if (tag.name == u"table") {
            if (!tag.isEnd && m_open.size() < deepestTable) {
                m_open.push_back({});
                m_open.back().number = m_tables++;
            } else if (tag.isEnd && !m_open.empty()) {
                endTable();
            }
            return;
        }
        if (m_open.empty()) {
            return;
        }
        Table& table = m_open.back();
        if (tag.name == u"tr") {
            endRow(table);
            if (!tag.isEnd) {
                startRow(table);
            }
        } else if (tag.name == u"td" || tag.name == u"th") {
            endCell(table);
            if (!tag.isEnd) {
                startCell(table, tag);
            }
        } else if (tag.name == u"caption") {
            table.inCaption = !tag.isEnd;
        } else if (tag.name == u"thead" || tag.name == u"tbody" || tag.name == u"tfoot") {
            endRow(table);
        } else if (tag.name == u"br" || ((tag.name == u"p" || tag.name == u"div" || tag.name == u"li"))) {
            if (table.inCell && !table.cell.trimmed().isEmpty() && (tag.name == u"br" || !tag.isEnd)) {
                table.cell += u'\n';
            }
        }
    }

    void addText(QStringView text)
    {
        if (m_open.empty()) {
            return;
        }
        Table& table = m_open.back();
        if (table.inCell) {
            for (const QChar character : text) {
                // Space of any kind is one space; line breaks come from the tags.
                if (character.isSpace()) {
                    if (!table.cell.isEmpty() && !table.cell.back().isSpace()) {
                        table.cell += u' ';
                    }
                } else if (character != cellSeparator) {
                    table.cell += character;
                }
            }
        } else if (table.inCaption) {
            table.caption += text;
        }
    }

    static void startRow(Table& table)
    {
        table.inRow = true;
        table.rowIsHeader = true;
        table.row.clear();
        fillBlocked(table);
    }

    // The columns that a cell of a row above reaches into stay empty.
    static void fillBlocked(Table& table)
    {
        for (auto blocked = table.blocked.find(table.row.size()); blocked != table.blocked.end();
             blocked = table.blocked.find(table.row.size())) {
            if (--blocked.value() <= 0) {
                table.blocked.erase(blocked);
            }
            table.row.append(QString());
        }
    }

    static void startCell(Table& table, const Tag& tag)
    {
        if (!table.inRow) {
            startRow(table);
        }
        table.inCell = true;
        table.cell.clear();
        table.columnSpan = spanOf(tag, QStringLiteral("colspan"));
        table.rowSpan = spanOf(tag, QStringLiteral("rowspan"));
        table.rowIsHeader = table.rowIsHeader && tag.name == u"th";
    }

    static void endCell(Table& table)
    {
        if (!table.inCell) {
            return;
        }
        table.inCell = false;
        QStringList lines = table.cell.split(u'\n');
        for (QString& line : lines) {
            line = line.trimmed();
        }
        QString text = lines.join(u'\n').trimmed();
        table.spanned += size_t(table.columnSpan) * size_t(table.rowSpan);
        const int columns = table.spanned > mostSpannedCells ? 1 : table.columnSpan;
        const int rowsBelow = table.spanned > mostSpannedCells ? 0 : table.rowSpan - 1;
        for (int i = 0; i < columns && table.row.size() < widestRow; ++i) {
            const qsizetype place = table.row.size();
            table.row.append(i == 0 ? text : QString());
            if (rowsBelow > 0) {
                table.blocked.insert(place, rowsBelow);
            }
        }
        fillBlocked(table);
    }

    static void endRow(Table& table)
    {
        endCell(table);
        if (!table.inRow) {
            return;
        }
        table.inRow = false;
        if (table.row.isEmpty()) {
            return;
        }
        if (table.rows.empty()) {
            table.firstRowIsHeader = table.rowIsHeader;
        }
        table.rows.push_back(table.row);
    }

    void endTable()
    {
        Table table = std::move(m_open.back());
        m_open.pop_back();
        endRow(table);
        if (!table.rows.empty()) {
            m_done.push_back(std::move(table));
        }
    }

    std::vector<TableSheet> sheets()
    {
        std::ranges::sort(m_done, {}, &Table::number);
        std::vector<TableSheet> result;
        for (const Table& table : m_done) {
            TableSheet sheet;
            sheet.name = table.caption.simplified();
            if (sheet.name.isEmpty()) {
                sheet.name = QCoreApplication::translate("chrono_compare::HtmlTables", "Table %1").arg(result.size() + 1);
            }
            sheet.syntax.delimiters = QString(cellSeparator);
            sheet.syntax.trims = false;
            for (const QStringList& row : table.rows) {
                sheet.rows.push_back({row.join(cellSeparator), LineEnding::LineFeed, false});
            }
            const bool isHeader = m_firstLine == TableFormatSettings::FirstLine::Detect
                ? table.firstRowIsHeader && sheet.rows.size() > 1
                : m_firstLine == TableFormatSettings::FirstLine::ColumnNames;
            sheet.headerRows = isHeader ? 1 : 0;
            result.push_back(std::move(sheet));
        }
        return result;
    }

    const QStringView m_text;
    const TableFormatSettings::FirstLine m_firstLine;
    const std::stop_token& m_stop;
    qsizetype m_place = 0;
    quint64 m_steps = 0;
    size_t m_tables = 0;
    std::vector<Table> m_open;
    std::vector<Table> m_done;
};

} // namespace

std::vector<TableSheet> htmlTables(const QString& text, TableFormatSettings::FirstLine firstLine,
                                   const std::stop_token& stop)
{
    return HtmlReader(text, firstLine, stop).run();
}

} // namespace chrono_compare
