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

#include <QByteArray>
#include <QFile>
#include <QList>
#include <QString>

#include <archive.h>
#include <archive_entry.h>

#include <utility>

// --- Version ------------------------------------------------------------
// spreadsheet_files.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

// Makes the spreadsheets the tests read.
namespace spreadsheet_files {

using Parts = QList<std::pair<QByteArray, QByteArray>>;

inline bool writeZip(const QString& path, const Parts& parts)
{
    archive* zip = archive_write_new();
    archive_write_set_format_zip(zip);
    bool ok = archive_write_open_filename(zip, QFile::encodeName(path).constData()) == ARCHIVE_OK;
    for (const auto& [name, bytes] : parts) {
        archive_entry* entry = archive_entry_new();
        archive_entry_set_pathname(entry, name.constData());
        archive_entry_set_size(entry, bytes.size());
        archive_entry_set_filetype(entry, AE_IFREG);
        archive_entry_set_perm(entry, 0644);
        ok = ok && archive_write_header(zip, entry) == ARCHIVE_OK
            && archive_write_data(zip, bytes.constData(), size_t(bytes.size())) == bytes.size();
        archive_entry_free(entry);
    }
    ok = archive_write_close(zip) == ARCHIVE_OK && ok;
    archive_write_free(zip);
    return ok;
}

// `sheets`: names with what stands between <sheetData> and </sheetData>.
inline Parts xlsxParts(const Parts& sheets, const QByteArray& strings = {}, const QByteArray& styles = {})
{
    const QByteArray office = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    const QByteArray main = "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"";
    const auto relation = [&](const QByteArray& id, const QByteArray& type, const QByteArray& target) {
        return "<Relationship Id=\"" + id + "\" Type=\"" + office + "/" + type + "\" Target=\"" + target + "\"/>";
    };
    const QByteArray open = "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    QByteArray tabs;
    QByteArray relations;
    Parts parts;
    for (qsizetype i = 0; i < sheets.size(); ++i) {
        const QByteArray number = QByteArray::number(i + 1);
        tabs += "<sheet name=\"" + sheets[i].first + "\" sheetId=\"" + number + "\" r:id=\"r" + number + "\""
            + (i == 1 ? " state=\"hidden\"" : "") + "/>";
        relations += relation("r" + number, "worksheet", "worksheets/sheet" + number + ".xml");
        // The last one first: the order within the file says nothing.
        parts.prepend({"xl/worksheets/sheet" + number + ".xml",
                       "<worksheet " + main + "><sheetData>" + sheets[i].second + "</sheetData></worksheet>"});
    }
    relations += relation("s1", "sharedStrings", "sharedStrings.xml") + relation("s2", "styles", "/xl/styles.xml");
    parts.prepend({"xl/sharedStrings.xml", "<sst " + main + ">" + strings + "</sst>"});
    parts.prepend({"xl/styles.xml", "<styleSheet " + main + ">" + styles + "</styleSheet>"});
    parts.prepend({"xl/_rels/workbook.xml.rels", open + relations + "</Relationships>"});
    parts.prepend({"xl/workbook.xml", "<workbook " + main + " xmlns:r=\"" + office + "\"><sheets>" + tabs
                       + "</sheets></workbook>"});
    parts.prepend({"_rels/.rels", open + relation("w", "officeDocument", "xl/workbook.xml") + "</Relationships>"});
    return parts;
}

// `body`: what stands within <office:spreadsheet>.
inline Parts odsParts(const QByteArray& body)
{
    const QByteArray space = "urn:oasis:names:tc:opendocument:xmlns:";
    return {{"mimetype", "application/vnd.oasis.opendocument.spreadsheet"},
            {"META-INF/manifest.xml", "<manifest/>"},
            {"content.xml", "<office:document-content xmlns:office=\"" + space + "office:1.0\" xmlns:table=\"" + space
                 + "table:1.0\" xmlns:text=\"" + space + "text:1.0\"><office:body><office:spreadsheet>" + body
                 + "</office:spreadsheet></office:body></office:document-content>"}};
}

inline QByteArray little(quint64 value, int bytes)
{
    QByteArray result;
    for (int i = 0; i < bytes; ++i) {
        result += char(value >> (8 * i) & 0xff);
    }
    return result;
}

inline QByteArray record(int id, const QByteArray& bytes)
{
    return little(quint64(id), 2) + little(quint64(bytes.size()), 2) + bytes;
}

inline QByteArray real(double value)
{
    quint64 bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return little(bits, 8);
}

// One stream in the container .xls files are.
inline QByteArray oleFile(const QString& streamName, QByteArray stream)
{
    constexpr int sector = 512;
    constexpr quint64 none = 0xffffffff;
    constexpr quint64 end = 0xfffffffe;
    stream = stream.leftJustified(std::max<qsizetype>(8 * sector, (stream.size() + sector - 1) / sector * sector), '\0');
    const int sectors = int(stream.size() / sector);
    QByteArray file = QByteArray::fromHex("d0cf11e0a1b11ae1") + QByteArray(16, '\0');
    file += little(0x3e, 2) + little(3, 2) + little(0xfffe, 2) + little(9, 2) + little(6, 2) + QByteArray(10, '\0');
    file += little(1, 4) + little(1, 4) + little(0, 4) + little(4096, 4); // the folder in sector 1
    file += little(end, 4) + little(0, 4) + little(end, 4) + little(0, 4) + little(0, 4);
    file += QByteArray(109 * 4 - 4, '\xff');
    QByteArray chains = little(0xfffffffd, 4) + little(end, 4);
    for (int i = 0; i < sectors; ++i) {
        chains += little(i + 1 == sectors ? end : quint64(i + 3), 4);
    }
    file += chains.leftJustified(sector, '\xff');
    const auto entry = [&](const QString& name, int kind, quint64 child, quint64 start, quint64 size) {
        QByteArray bytes;
        for (const QChar character : name) {
            bytes += little(character.unicode(), 2);
        }
        return bytes.leftJustified(64, '\0') + little(quint64(name.size() + 1) * 2, 2) + little(quint64(kind), 1)
            + little(1, 1) + little(none, 4) + little(none, 4) + little(child, 4) + QByteArray(36, '\0')
            + little(start, 4) + little(size, 8);
    };
    QByteArray folder = entry(QStringLiteral("Root Entry"), 5, 1, end, 0)
        + entry(streamName, 2, none, 2, quint64(stream.size()));
    return file + folder.leftJustified(sector, '\0') + stream;
}

// Two sheets: texts, numbers, a date, a truth value and an error; the second one is hidden.
inline QByteArray xlsFile()
{
    const auto begin = [](int kind) {
        return record(0x809, little(0x600, 2) + little(quint64(kind), 2) + little(0x0dbb, 2) + little(0x07cc, 2)
                          + little(0, 4) + little(6, 4));
    };
    const auto style = [](int format) {
        return record(0xe0, little(0, 2) + little(quint64(format), 2) + QByteArray(16, '\0'));
    };
    const auto text = [](const QByteArray& latin) {
        return little(quint64(latin.size()), 2) + little(0, 1) + latin;
    };
    const auto sheet = [](quint64 place, int state, const QByteArray& name) {
        return record(0x85, little(place, 4) + little(quint64(state), 1) + little(0, 1)
                          + little(quint64(name.size()), 1) + little(0, 1) + name);
    };
    const auto globals = [&](quint64 first, quint64 second) {
        return begin(5) + record(0x42, little(1200, 2)) + record(0x41e, little(164, 2) + text("yyyy-mm-dd")) + style(0)
            + style(164) + style(2) + sheet(first, 0, "Orders") + sheet(second, 1, "Secret")
            + record(0xfc, little(2, 4) + little(2, 4) + text("Name") + text("Bolt")) + record(0x0a, {});
    };
    const auto cell = [](int id, int row, int column, int xf, const QByteArray& bytes) {
        return record(id, little(quint64(row), 2) + little(quint64(column), 2) + little(quint64(xf), 2) + bytes);
    };
    const QByteArray one = begin(0x10) + cell(0xfd, 0, 0, 0, little(0, 4)) + cell(0xfd, 0, 1, 0, little(1, 4))
        + cell(0x203, 1, 0, 1, real(45292)) + cell(0x203, 1, 1, 2, real(1.5)) + cell(0x205, 1, 2, 0, little(1, 2))
        + cell(0x205, 1, 3, 0, little(0x0107, 2)) + record(0x0a, {});
    const QByteArray two = begin(0x10) + cell(0x203, 0, 0, 0, real(0.1)) + record(0x0a, {});
    const quint64 first = quint64(globals(0, 0).size());
    return oleFile(QStringLiteral("Workbook"), globals(first, first + quint64(one.size())) + one + two);
}

} // namespace spreadsheet_files
