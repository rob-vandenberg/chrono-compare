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

#include "../spreadsheet_files.h"

#include "formats/file_format_list.h"
#include "formats/file_format_list.h"
#include "tablecompare/spreadsheet_number_format.h"
#include "tablecompare/table_source.h"
#include "tablecompare/xls_child.h"
#include "tablecompare/xls_tables.h"

#include <QTemporaryDir>
#include <QTest>

// --- Version ------------------------------------------------------------
// test_spreadsheet_source.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

using namespace chrono_compare;
using namespace spreadsheet_files;

namespace {

FileFormat spreadsheetFormat()
{
    FileFormat format;
    format.kind = FileFormatKind::Table;
    format.table.detectType = false;
    format.table.type = TableFormatSettings::Type::Spreadsheet;
    format.table.firstLine = TableFormatSettings::FirstLine::Data;
    format.table.useSystemRegion = false;
    return format;
}

TableContent contentOf(const QString& path, const std::stop_token& stop = {})
{
    const TableReadRequest request{path, spreadsheetFormat(), {}};
    return tableSourceFor(request).read(request, stop, {});
}

QString rowText(const TableContent& content, size_t sheet, int row)
{
    return content.sheets.at(sheet).cells(row).join(u'|');
}

bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

// The kind of problem is told, and nothing is left of what was read.
bool failsWith(const TableContent& content, const char* words)
{
    const bool as = content.sheets.empty() && content.error.reason.contains(QLatin1String(words));
    if (!as) {
        qWarning() << "told instead:" << content.error.reason << content.sheets.size();
    }
    return as;
}

} // namespace

class TestSpreadsheetSource : public QObject
{
    Q_OBJECT

private slots:
    void init() { QVERIFY(m_folder.isValid()); }
    void numbers_are_shown_as_their_formats_say_data();
    void numbers_are_shown_as_their_formats_say();
    void the_sheets_of_a_workbook_are_read();
    void the_sheets_of_an_open_document_are_read();
    void the_sheets_of_an_old_workbook_are_read();
    void the_format_is_found_by_the_name();
    void a_spreadsheet_is_not_written();
    void a_web_page_named_as_a_spreadsheet_is_a_web_page();
    void a_cut_off_file_fails_only_itself();
    void a_damaged_old_workbook_fails_only_itself();
    void a_small_file_that_becomes_endless_is_refused();
    void a_file_with_a_password_says_so();
    void a_zip_file_that_is_no_spreadsheet_says_so();
    void a_child_that_dies_or_hangs_fails_only_its_file();
    void a_cancelled_file_is_not_read();

private:
    QString path(const char* name) const { return m_folder.filePath(QLatin1String(name)); }
    QTemporaryDir m_folder;
};

void TestSpreadsheetSource::numbers_are_shown_as_their_formats_say_data()
{
    QTest::addColumn<double>("value");
    QTest::addColumn<QString>("format");
    QTest::addColumn<QString>("shown");
    QTest::newRow("general") << 1234.5 << "General" << "1234.5";
    QTest::newRow("general sum") << 0.1 + 0.2 << "General" << "0.3";
    QTest::newRow("general large") << 1.5e20 << "General" << "1.5E+20";
    QTest::newRow("whole") << 2.5 << "0" << "3";
    QTest::newRow("halves go up") << 1.005 << "0.00" << "1.01";
    QTest::newRow("thousands") << 1234567.891 << "#,##0.00" << "1,234,567.89";
    QTest::newRow("in thousands") << 1234567.0 << "#,##0," << "1,235";
    QTest::newRow("percent") << 0.285 << "0.0%" << "28.5%";
    QTest::newRow("negative in brackets") << -12.0 << "#,##0.00_);[Red](#,##0.00)" << "(12.00)";
    QTest::newRow("accounting") << 12.0 << "_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)"
                                << "$12.00";
    QTest::newRow("euro") << 12.5 << "[$€-413] #,##0.00" << "€ 12.50";
    QTest::newRow("scientific") << 12345.0 << "0.00E+00" << "1.23E+04";
    QTest::newRow("leading zeros") << 42.0 << "00000" << "00042";
    QTest::newRow("phone number") << 5551234.0 << "000\\-0000" << "555-1234";
    QTest::newRow("fraction") << 1.75 << "# ?/?" << "1 3/4";
    QTest::newRow("condition") << 150.0 << "[>100]\"high\";0" << "high";
    QTest::newRow("date") << 45292.0 << "yyyy\\-mm\\-dd" << "2024-01-01";
    QTest::newRow("date with name") << 45292.0 << "d-mmm-yy" << "1-Jan-24";
    QTest::newRow("date and time") << 45292.75 << "d/m/yyyy h:mm AM/PM" << "1/1/2024 6:00 PM";
    QTest::newRow("minutes") << 0.5 + 1.0 / 1440 << "hh:mm:ss" << "12:01:00";
    QTest::newRow("hours that go on") << 1.5 << "[h]:mm:ss" << "36:00:00";
    QTest::newRow("tenths") << 0.25 + 1.5 / 86400 << "mm:ss.0" << "00:01.5";
    QTest::newRow("29 February 1900") << 60.0 << "yyyy-mm-dd" << "1900-02-29";
}

void TestSpreadsheetSource::numbers_are_shown_as_their_formats_say()
{
    QFETCH(double, value);
    QFETCH(QString, format);
    const TableValueReader region(spreadsheetFormat().table);
    QTEST(spreadsheetNumber(value, format, false, region), "shown");
}

void TestSpreadsheetSource::the_sheets_of_a_workbook_are_read()
{
    const QByteArray styles = "<numFmts><numFmt numFmtId=\"164\" formatCode=\"yyyy\\-mm\\-dd\"/></numFmts>"
                              "<cellXfs><xf numFmtId=\"0\"/><xf numFmtId=\"164\"/><xf numFmtId=\"14\"/></cellXfs>";
    const QByteArray strings = "<si><t>Name</t></si><si><r><t>Nut </t></r><r><t>&amp; bolt</t></r><rPh><t>x</t></rPh></si>";
    const QByteArray orders =
        "<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"C1\" t=\"inlineStr\"><is><t>a_x000A_b</t></is></c></row>"
        "<row r=\"3\"><c r=\"A3\" t=\"s\"><v>1</v></c><c r=\"B3\" s=\"1\"><v>45292</v></c>"
        "<c r=\"C3\" s=\"2\"><v>45293</v></c><c r=\"D3\" t=\"b\"><v>1</v></c><c r=\"E3\" t=\"e\"><v>#DIV/0!</v></c>"
        "<c r=\"F3\"><f>1+1</f><v>2</v></c><c r=\"G3\" t=\"str\"><f>\"x\"</f><v>x</v></c></row>";
    QVERIFY(writeZip(path("a.xlsx"), xlsxParts({{"Orders", orders}, {"Secret", "<row><c><v>7</v></c></row>"}}, strings,
                                               styles)));
    const TableContent content = contentOf(path("a.xlsx"));
    QVERIFY2(content.error.ok(), qPrintable(content.error.reason));
    QVERIFY(!content.canBeSaved);
    QCOMPARE(content.sheets.size(), size_t(2));
    QCOMPARE(content.sheets[0].name, QStringLiteral("Orders"));
    QCOMPARE(content.sheets[1].name, QStringLiteral("Secret"));
    QCOMPARE(content.sheets[0].rows.size(), size_t(3));
    QCOMPARE(rowText(content, 0, 0), QStringLiteral("Name||a\nb"));
    QCOMPARE(rowText(content, 0, 2), QStringLiteral("Nut & bolt|2024-01-01|1/2/2024|TRUE|#DIV/0!|2|x"));
    QCOMPARE(rowText(content, 1, 0), QStringLiteral("7"));
}

void TestSpreadsheetSource::the_sheets_of_an_open_document_are_read()
{
    const QByteArray cell = "<table:table-cell office:value-type=\"float\" office:value=\"5\"><text:p>5.00</text:p>";
    QVERIFY(writeZip(
        path("a.ods"),
        odsParts("<table:table table:name=\"One\"><table:table-column/><table:table-row>"
                 "<table:table-cell table:number-columns-repeated=\"2\" table:number-columns-spanned=\"2\">"
                 "<text:p>two<text:s text:c=\"2\"/>words</text:p><text:p>below</text:p></table:table-cell>"
                 "<table:covered-table-cell><text:p>hidden</text:p></table:covered-table-cell>"
                 + cell + "<office:annotation><text:p>note</text:p></office:annotation></table:table-cell>"
                 "<table:table-cell table:number-columns-repeated=\"16000\"/></table:table-row>"
                 "<table:table-row table:number-rows-repeated=\"2\"><table:table-cell/></table:table-row>"
                 "<table:table-row table:number-rows-repeated=\"2\"><table:table-cell office:value-type=\"boolean\" "
                 "office:boolean-value=\"true\"/></table:table-row>"
                 "<table:table-row table:number-rows-repeated=\"1048571\"><table:table-cell "
                 "table:number-columns-repeated=\"16384\"/></table:table-row></table:table>"
                 "<table:table table:name=\"Two\"><table:table-row/></table:table>")));
    const TableContent content = contentOf(path("a.ods"));
    QVERIFY2(content.error.ok(), qPrintable(content.error.reason));
    QCOMPARE(content.sheets.size(), size_t(2));
    QCOMPARE(rowText(content, 0, 0), QStringLiteral("two  words\nbelow|two  words\nbelow||5.00"));
    QCOMPARE(content.sheets[0].rows.size(), size_t(5));
    QCOMPARE(rowText(content, 0, 2), QString());
    QCOMPARE(rowText(content, 0, 4), QStringLiteral("true"));
    QCOMPARE(content.sheets[1].name, QStringLiteral("Two"));
}

void TestSpreadsheetSource::the_sheets_of_an_old_workbook_are_read()
{
    QVERIFY(writeFile(path("a.xls"), xlsFile()));
    const TableContent content = contentOf(path("a.xls"));
    QVERIFY2(content.error.ok(), qPrintable(content.error.reason));
    QCOMPARE(content.sheets.size(), size_t(2));
    QCOMPARE(content.sheets[0].name, QStringLiteral("Orders"));
    QCOMPARE(rowText(content, 0, 0), QStringLiteral("Name|Bolt"));
    QCOMPARE(rowText(content, 0, 1), QStringLiteral("2024-01-01|1.50|TRUE|#DIV/0!"));
    QCOMPARE(content.sheets[1].name, QStringLiteral("Secret"));
    QCOMPARE(rowText(content, 1, 0), QStringLiteral("0.1"));
}

void TestSpreadsheetSource::the_format_is_found_by_the_name()
{
    const FileFormatFinder finder(defaultFileFormats());
    for (const char* name : {"Book.xlsx", "book.xlsm", "BOOK.XLS", "book.ods"}) {
        const std::optional<FileFormat> format = finder.find(QLatin1String(name), FileFormatKind::Table);
        QVERIFY(format);
        QCOMPARE(format->id, QStringLiteral("builtin.spreadsheets"));
    }
}

void TestSpreadsheetSource::a_spreadsheet_is_not_written()
{
    const QByteArray bytes = xlsFile();
    QVERIFY(writeFile(path("kept.xls"), bytes));
    const TableReadRequest request{path("kept.xls"), spreadsheetFormat(), {}};
    const TableSource& source = tableSourceFor(request);
    QVERIFY(!source.save(request.path, request, {}, {}, {}, {}).ok());
    QFile file(request.path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), bytes);
    // One that is not there yet neither.
    QVERIFY(!contentOf(path("new.xlsx")).canBeSaved);
}

void TestSpreadsheetSource::a_web_page_named_as_a_spreadsheet_is_a_web_page()
{
    QVERIFY(writeFile(path("export.xls"), "<html><table><tr><td>a</td><td>b</td></tr></table></html>"));
    const TableContent content = contentOf(path("export.xls"));
    QVERIFY(content.error.ok());
    QCOMPARE(rowText(content, 0, 0), QStringLiteral("a|b"));
}

void TestSpreadsheetSource::a_cut_off_file_fails_only_itself()
{
    QByteArray rows;
    for (int i = 0; i < 3000; ++i) {
        rows += "<row><c><v>" + QByteArray::number(i * 7919) + "</v></c></row>";
    }
    QVERIFY(writeZip(path("whole.xlsx"), xlsxParts({{"One", rows}})));
    QFile file(path("whole.xlsx"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray bytes = file.readAll();
    QVERIFY(writeFile(path("cut.xlsx"), bytes.left(bytes.size() / 2)));
    QVERIFY(failsWith(contentOf(path("cut.xlsx")), "damaged"));
    QVERIFY(writeFile(path("cut.xls"), xlsFile().left(1500)));
    QVERIFY(failsWith(contentOf(path("cut.xls")), "damaged"));
}

void TestSpreadsheetSource::a_damaged_old_workbook_fails_only_itself()
{
    // The bytes of the workbook itself are overwritten, as on a bad disk.
    QByteArray bytes = xlsFile();
    for (qsizetype i = 1536 + 24; i < 1536 + 300; i += 3) {
        bytes[i] = char(i * 37);
    }
    QVERIFY(writeFile(path("damaged.xls"), bytes));
    const TableContent content = contentOf(path("damaged.xls"));
    QVERIFY(!content.error.ok() || !content.sheets.empty());
}

void TestSpreadsheetSource::a_small_file_that_becomes_endless_is_refused()
{
    const QByteArray spaces(qsizetype(80) * 1024 * 1024, ' ');
    QVERIFY(writeZip(path("bomb.xlsx"), xlsxParts({{"One", spaces}})));
    QVERIFY(QFileInfo(path("bomb.xlsx")).size() < 1024 * 1024);
    QVERIFY(failsWith(contentOf(path("bomb.xlsx")), "too large"));
    // Few bytes that say that a long text stands in every cell.
    const QByteArray text(30000, 'x');
    QVERIFY(writeZip(path("bomb.ods"),
                     odsParts("<table:table table:name=\"One\"><table:table-row table:number-rows-repeated=\"1048576\">"
                              "<table:table-cell table:number-columns-repeated=\"16384\"><text:p>"
                              + text + "</text:p></table:table-cell></table:table-row></table:table>")));
    QVERIFY(failsWith(contentOf(path("bomb.ods")), "too large"));
}

void TestSpreadsheetSource::a_file_with_a_password_says_so()
{
    QVERIFY(writeFile(path("locked.xlsx"), oleFile(QStringLiteral("EncryptedPackage"), QByteArray(5000, '\x5a'))));
    QVERIFY(failsWith(contentOf(path("locked.xlsx")), "password"));
    Parts parts = odsParts({});
    parts[1].second = "<manifest><file-entry><encryption-data/></file-entry></manifest>";
    parts[2].second = QByteArray(500, '\x5a');
    QVERIFY(writeZip(path("locked.ods"), parts));
    QVERIFY(failsWith(contentOf(path("locked.ods")), "password"));
}

void TestSpreadsheetSource::a_zip_file_that_is_no_spreadsheet_says_so()
{
    QVERIFY(writeZip(path("plain.xlsx"), {{"readme.txt", "hello"}}));
    QVERIFY(failsWith(contentOf(path("plain.xlsx")), "not a spreadsheet"));
}

void TestSpreadsheetSource::a_child_that_dies_or_hangs_fails_only_its_file()
{
    QVERIFY(writeFile(path("a.xls"), xlsFile()));
    const XlsChildProgram own = XlsChildProgram::instance();
    const auto restore = qScopeGuard([&] { XlsChildProgram::instance() = own; });
    const auto run = [&](const QByteArray& does, std::chrono::milliseconds mostTime = std::chrono::seconds(8)) {
        const QString script = path("child.sh");
        if (!writeFile(script, "#!/bin/sh\n" + does + "\n")
            || !QFile::setPermissions(script, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
            return TableContent();
        }
        XlsChildProgram::instance() = {script, mostTime};
        return contentOf(path("a.xls"));
    };
    QVERIFY(failsWith(run("kill -SEGV $$"), "damaged"));
    QVERIFY(failsWith(run("printf CCX1"), "damaged"));
    QVERIFY(failsWith(run("exec sleep 30", std::chrono::milliseconds(300)), "too large"));
    XlsChildProgram::instance().path = path("nowhere");
    QVERIFY(failsWith(contentOf(path("a.xls")), "could not be started"));
}

void TestSpreadsheetSource::a_cancelled_file_is_not_read()
{
    QVERIFY(writeZip(path("a.xlsx"), xlsxParts({{"One", "<row><c><v>1</v></c></row>"}})));
    QVERIFY(writeFile(path("a.xls"), xlsFile()));
    std::stop_source stop;
    stop.request_stop();
    QCOMPARE(contentOf(path("a.xlsx"), stop.get_token()).error.kind, FileErrorKind::Cancelled);
    QCOMPARE(contentOf(path("a.xls"), stop.get_token()).error.kind, FileErrorKind::Cancelled);
}

// The test is the child too.
int main(int argc, char* argv[])
{
    if (const std::optional<int> ended = runXlsChild(argc, argv)) {
        return *ended;
    }
    QCoreApplication application(argc, argv);
    QLocale::setDefault(QLocale::c()); // for the names of the months
    TestSpreadsheetSource test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_spreadsheet_source.moc"
