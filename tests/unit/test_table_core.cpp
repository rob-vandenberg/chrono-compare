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

#include "tablecompare/table_comparison.h"
#include "tablecompare/table_detection.h"
#include "tablecompare/text_table_source.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_table_core.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

using namespace chrono_compare;

namespace {

FileFormat csvFormat()
{
    FileFormat format;
    format.kind = FileFormatKind::Table;
    format.table.useSystemRegion = false;
    return format;
}

TableSheets sheetsOf(const QString& text, const FileFormat& format = csvFormat())
{
    TableDocument document;
    document.reset(tableContentOfText(text, format).sheets);
    return document.snapshot();
}

TableSheetComparison compared(const QString& left, const QString& right, const TableSessionSettings& settings = {},
                              const QList<ManualAlignment>& alignments = {})
{
    TableCompareRequest request;
    if (!alignments.isEmpty()) {
        request.alignments.insert(0, alignments);
    }
    request.left = sheetsOf(left);
    request.right = sheetsOf(right);
    request.leftReader = TableValueReader(csvFormat().table);
    request.rightReader = request.leftReader;
    request.settings = settings;
    const std::optional<TableComparison> comparison = compareTables(request, {});
    return comparison ? comparison->front() : TableSheetComparison();
}

QString rowsText(const TableSheetComparison& comparison)
{
    QStringList rows;
    for (const TableComparedRow& row : comparison.rows) {
        static const char kinds[] = "=~!";
        rows.append(QStringLiteral("%1%2%3").arg(row.left).arg(QLatin1Char(kinds[int(row.kind)])).arg(row.right));
    }
    return rows.join(QLatin1Char(' '));
}

TableColumnHandling keyColumn()
{
    TableColumnHandling handling;
    handling.key = true;
    return handling;
}

} // namespace

class TestTableCore : public QObject
{
    Q_OBJECT

private slots:
    void a_quoted_record_is_read_and_changed_in_place();
    void cells_at_fixed_places_keep_their_places();
    void the_delimiter_and_the_names_are_found_out();
    void a_quote_without_an_end_does_not_swallow_the_file();
    void numbers_and_dates_are_read_as_the_region_writes_them();
    void rows_are_aligned_by_their_content();
    void key_columns_join_rows_in_any_order();
    void a_row_put_beside_another_twice_stands_once();
    void columns_in_another_order_are_found_by_their_names();
    void tolerances_and_unimportant_columns_are_unimportant_differences();
    void sorted_rows_are_compared_in_any_order();
    void the_tables_of_a_page_are_its_sheets();
    void an_edit_is_undone_and_the_rows_follow_it();
    void what_was_not_edited_is_saved_as_it_was();
    void a_binary_or_missing_file_fails_only_itself();
    void a_comparison_can_be_cancelled();
    void the_settings_are_stored_and_read_again();
};

void TestTableCore::a_quoted_record_is_read_and_changed_in_place()
{
    TableRecordSyntax syntax;
    syntax.qualifier = u'"';
    const QString record = QStringLiteral("1 , \"Smith, \"\"J\"\"\",, x");
    QCOMPARE(syntax.cells(record), QStringList({"1", "Smith, \"J\"", "", "x"}));
    QCOMPARE(syntax.withCell(record, 0, "2").value(), QStringLiteral("2 , \"Smith, \"\"J\"\"\",, x"));
    QCOMPARE(syntax.withCell(record, 2, "a,b").value(), QStringLiteral("1 , \"Smith, \"\"J\"\"\",\"a,b\", x"));
    QCOMPARE(syntax.withCell("a", 2, "c").value(), QStringLiteral("a,,c"));
    QCOMPARE(syntax.withoutColumn("a,b,c", 1).value(), QStringLiteral("a,c"));
    QCOMPARE(syntax.withoutColumn("a,b,c", 2).value(), QStringLiteral("a,b"));
    QCOMPARE(syntax.withNewColumn("a,b", 0).value(), QStringLiteral(",a,b"));
    TableRecordSyntax spaces;
    spaces.delimiters = QStringLiteral(" ");
    spaces.consecutiveAsOne = true;
    QCOMPARE(spaces.cells(u"  a   b c "), QStringList({"a", "b", "c"}));
    // Without a qualifier a cell cannot hold the delimiter.
    QVERIFY(!spaces.withCell("a b", 1, "x y"));
}

void TestTableCore::cells_at_fixed_places_keep_their_places()
{
    const TableRecordSyntax syntax{.kind = TableRecordSyntax::Kind::Fixed, .widths = {5, 6}};
    const QString record = QStringLiteral("ab       12name");
    QCOMPARE(syntax.cells(record), QStringList({"ab", "12", "name"}).mid(0, 3));
    QCOMPARE(syntax.withCell(record, 0, "abcd").value().left(5), QStringLiteral("abcd "));
    QCOMPARE(syntax.withCell("ab     12  name", 2, "n").value().trimmed(), QStringLiteral("ab     12  n"));
    QVERIFY(!syntax.withCell(record, 0, "abcdef"));
}

void TestTableCore::the_delimiter_and_the_names_are_found_out()
{
    const TableSheets semicolons = sheetsOf("Name;Price\nOne;1,50\nTwo;2,50\nThree;3,75\n");
    QCOMPARE(semicolons.front()->syntax.delimiters, QStringLiteral(";"));
    const TableSheets names = sheetsOf("Name,Price\nOne,1.50\nTwo,2.50\n");
    QCOMPARE(names.front()->headerRows, 1);
    QCOMPARE(names.front()->columnNames(), QStringList({"Name", "Price"}));
    QCOMPARE(sheetsOf("1,2\n3,4\n").front()->headerRows, 0);
    const TableSheets fixed = sheetsOf("apple   10  red\npear     7  green\nplum    12  blue\n");
    QCOMPARE(fixed.front()->syntax.kind, TableRecordSyntax::Kind::Fixed);
    QCOMPARE(fixed.front()->cells(1), QStringList({"pear", "7", "green"}));
}

void TestTableCore::a_quote_without_an_end_does_not_swallow_the_file()
{
    const TableSheets sheets = sheetsOf("a,b\n\"two\nlines\",c\n\"open,d\ne,f\n");
    QCOMPARE(sheets.front()->rows.size(), size_t(4));
    QCOMPARE(sheets.front()->cells(1), QStringList({"two\nlines", "c"}));
}

void TestTableCore::numbers_and_dates_are_read_as_the_region_writes_them()
{
    TableFormatSettings settings;
    settings.useSystemRegion = false;
    const TableValueReader american(settings);
    QCOMPARE(american.number(u"1,234.50").value(), 1234.5);
    QCOMPARE(american.number(u"-2e3").value(), -2000.0);
    QVERIFY(!american.number(u"007"));
    QVERIFY(!american.number(u"12,34"));
    QVERIFY(!american.number(u"1.2.3"));
    QCOMPARE(american.date(u"12/31/2026 2:30 PM").value() - american.date(u"2026-12-31").value(), qint64(52200));
    QVERIFY(!american.date(u"31/12/2026"));
    settings.decimalSeparator = QStringLiteral(",");
    settings.thousandsSeparator = QStringLiteral(".");
    settings.dateOrder = TableFormatSettings::DateOrder::DayMonthYear;
    settings.dateSeparator = QStringLiteral("-");
    const TableValueReader dutch(settings);
    QCOMPARE(dutch.number(u"1.234,50").value(), 1234.5);
    QCOMPARE(dutch.date(u"31-12-2026").value(), american.date(u"12/31/26").value());
}

void TestTableCore::rows_are_aligned_by_their_content()
{
    const TableSheetComparison comparison =
        compared("id,name\n1,apple\n2,pear\n3,plum\n4,grape\n", "id,name\n1,apple\n3,plum\n4,grapes\n5,fig\n");
    QCOMPARE(rowsText(comparison), QStringLiteral("1=1 2!-1 3=2 4!3 -1!4"));
    QCOMPARE(comparison.statistics.differenceRows(false), 3);
    QCOMPARE(comparison.kind(), DifferenceKind::Important);
    QCOMPARE(comparison.columns.at(0).kind, DifferenceKind::Same);
    QCOMPARE(comparison.columns.at(1).kind, DifferenceKind::Important);
    QCOMPARE(compared("1,a\n2,b\n", "1,a\n2,b\n").kind(), DifferenceKind::Same);
}

void TestTableCore::key_columns_join_rows_in_any_order()
{
    TableSessionSettings settings;
    settings.sheets[0].columns.insert(QStringLiteral("left-0"), keyColumn());
    const TableSheetComparison comparison = compared("3,c\n10,x\n1,a\n", "10,y\n1,a\n4,d\n", settings);
    QCOMPARE(rowsText(comparison), QStringLiteral("2=1 0!-1 -1!2 1!0"));
}

void TestTableCore::a_row_put_beside_another_twice_stands_once()
{
    TableSessionSettings settings;
    settings.sheets[0].columns.insert(QStringLiteral("left-0"), keyColumn());
    const TableSheetComparison comparison = compared("1,a\n2,b\n", "5,x\n", settings, {{0, 0}, {1, 0}});
    QCOMPARE(rowsText(comparison), QStringLiteral("0!-1 1!0"));
}

void TestTableCore::columns_in_another_order_are_found_by_their_names()
{
    const TableSheetComparison comparison =
        compared("Id,Name,Old\n1,apple,q\n2,pear,r\n", "Name,New,Id\napple,q,1\npear,s,2\n");
    QCOMPARE(comparison.columns.size(), size_t(3));
    QCOMPARE(comparison.columns.at(0).place, (TablePair{0, 2}));
    QCOMPARE(comparison.columns.at(1).place, (TablePair{1, 0}));
    QCOMPARE(comparison.columns.at(2).place, (TablePair{2, 1}));
    QVERIFY(comparison.columns.at(2).namesDiffer);
    QCOMPARE(rowsText(comparison), QStringLiteral("1=1 2!2"));
    TableSessionSettings custom;
    custom.sheets[0].columnAlignment = TableNameAlignment::Custom;
    custom.sheets[0].customColumns = {{0, 1}, {1, 0}, {7, 7}};
    QCOMPARE(compared("1,2\n", "2,1\n", custom).rows.front().kind, DifferenceKind::Same);
}

void TestTableCore::tolerances_and_unimportant_columns_are_unimportant_differences()
{
    TableSessionSettings settings;
    QCOMPARE(rowsText(compared("a,1.0\n", "a,1.00\n", settings)), QStringLiteral("0~0"));
    QCOMPARE(rowsText(compared("A,1.0\n", "a,1.1\n", settings)), QStringLiteral("0!0"));
    settings.defaultColumn.ignoreCase = true;
    settings.defaultColumn.numericTolerance = 0.1;
    settings.defaultColumn.dateTolerance = 3600;
    QCOMPARE(rowsText(compared("A,1.0,1/1/2026 10:00\n", "a,1.1,1/1/2026 10:59\n", settings)),
             QStringLiteral("0~0"));
    settings.sheets[0].columns.insert(QStringLiteral("left-1"),
                                      {.useDefault = false, .type = TableColumnHandling::Type::Text});
    QCOMPARE(rowsText(compared("A,1.0\n", "a,1.1\n", settings)), QStringLiteral("0!0"));
    settings.sheets[0].columns[QStringLiteral("left-1")].unimportant = true;
    QCOMPARE(rowsText(compared("A,1.0\n", "a,9\n", settings)), QStringLiteral("0~0"));
}

void TestTableCore::sorted_rows_are_compared_in_any_order()
{
    TableSessionSettings settings;
    settings.defaultRows.method = TableRowMethod::Sorted;
    QCOMPARE(rowsText(compared("2,b\n10,c\n1,a\n", "10,c\n1,a\n2,b\n", settings)), QStringLiteral("2=1 0=2 1=0"));
}

void TestTableCore::the_tables_of_a_page_are_its_sheets()
{
    const TableContent page = tableContentOfText(
        "<!DOCTYPE html><html><body><script>if (a < b) '<table>';</script>"
        "<table><caption>Prices</caption><tr><th>Name<th>Price</tr>"
        "<tr><td>Caf&eacute; &amp; more</td><td>1<br>2</td></tr>"
        "<tr><td rowspan=2>Both</td><td>3</td></tr><tr><td>4</td></tr></table>"
        "<p>a < b <table><tr><td colspan='2'>wide</td><td><table><tr><td>inner</table></td></tr>",
        csvFormat());
    QVERIFY(!page.canBeSaved);
    QCOMPARE(page.sheets.size(), size_t(3));
    QCOMPARE(page.sheets.at(0).name, QStringLiteral("Prices"));
    QCOMPARE(page.sheets.at(0).columnNames(), QStringList({"Name", "Price"}));
    QCOMPARE(page.sheets.at(0).cells(1), QStringList({QStringLiteral("Café & more"), "1\n2"}));
    QCOMPARE(page.sheets.at(0).cells(3), QStringList({"", "4"}));
    QCOMPARE(page.sheets.at(1).cells(0), QStringList({"wide", "", ""}));
    QCOMPARE(page.sheets.at(2).cells(0), QStringList({"inner"}));
    QVERIFY(!tableContentOfText("<html><p>No table</p></html>", csvFormat()).error.ok());
}

void TestTableCore::an_edit_is_undone_and_the_rows_follow_it()
{
    TableDocument document;
    document.reset(tableContentOfText("1\n2\n3\n4\n", csvFormat()).sheets);
    const TableSheets before = document.snapshot();
    std::vector<TableComparedRow> rows{{0, 0}, {1, -1}, {2, 1}, {-1, 2}, {3, 3}};
    const TableEdit edit{{0, 1, 1, {}}, {0, 3, 0, {{.text = QStringLiteral("new")}}}};
    document.apply(edit);
    QCOMPARE(document.sheet(0).rows.size(), size_t(4));
    QCOMPARE(document.sheet(0).rows.at(2).text, QStringLiteral("new"));
    QCOMPARE(before.front()->rows.at(1).text, QStringLiteral("2"));
    followTableEdit(rows, true, 0, edit, {{2, 2}});
    QCOMPARE(rows.size(), size_t(4));
    QCOMPARE(rows.at(1).left, 1);
    QCOMPARE(rows.at(2).left, 2);
    QCOMPARE(rows.at(2).right, 2);
    QCOMPARE(rows.at(3).left, 3);
    QVERIFY(document.isModified());
    document.undo();
    QVERIFY(!document.isModified());
    QCOMPARE(document.sheet(0).rows.at(1).text, QStringLiteral("2"));
    document.redo();
    QCOMPARE(document.sheet(0).rows.at(2).text, QStringLiteral("new"));
}

void TestTableCore::what_was_not_edited_is_saved_as_it_was()
{
    const QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("table.csv"));
    const QByteArray bytes = "\xEF\xBB\xBFid, name\r\n1, \"a \"\"b\"\"\"\r\n2 ,\"two\nlines\"\n3,\xFF\r\n4,last";
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size());
    file.close();
    const TableReadRequest request{path, csvFormat(), QStringLiteral("UTF-8")};
    const TableSource& source = tableSourceFor(request);
    const TableContent content = source.read(request, {}, {});
    QVERIFY(content.error.ok());
    TableDocument document;
    document.reset(content.sheets);
    TextSaveOptions options;
    options.encoding = content.encoding;
    options.encodingWhenRead = content.encodingWhenRead;
    options.expected = content.stamp;
    const auto saved = [&] {
        const TextSaveResult result = source.save(path, request, content, document.snapshot(), options, {});
        options.expected = result.stamp;
        return file.open(QIODevice::ReadOnly) && result.ok() ? (file.seek(0), file.readAll()) : QByteArray();
    };
    QCOMPARE(saved(), bytes);
    file.close();
    TableRow row = document.sheet(0).rows.at(1);
    row.text = document.sheet(0).syntax.withCell(row.text, 0, QStringLiteral("9")).value();
    document.apply({{0, 1, 1, {row}}});
    QCOMPARE(saved(), QByteArray(bytes).replace("\n1, ", "\n9, "));
}

void TestTableCore::a_binary_or_missing_file_fails_only_itself()
{
    const QTemporaryDir folder;
    QFile file(folder.filePath(QStringLiteral("program.csv")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray("\x7f" "ELF\0\0\0\1\2\3\0\0", 12).repeated(100));
    file.close();
    const TableReadRequest binary{file.fileName(), csvFormat(), {}};
    QVERIFY(!tableSourceFor(binary).read(binary, {}, {}).error.ok());
    const TableReadRequest missing{folder.filePath(QStringLiteral("none.csv")), csvFormat(), {}};
    const TableContent content = tableSourceFor(missing).read(missing, {}, {});
    QVERIFY(content.error.ok());
    QVERIFY(!content.exists);
}

void TestTableCore::a_comparison_can_be_cancelled()
{
    TableCompareRequest request;
    request.left = sheetsOf("1,a\n2,b\n");
    request.right = sheetsOf("1,a\n2,c\n");
    CompareControl control;
    control.isCancelled = [] { return true; };
    QVERIFY(!compareTables(request, control));
}

void TestTableCore::the_settings_are_stored_and_read_again()
{
    TableSessionSettings settings;
    settings.sides[0].encoding = QStringLiteral("UTF-16LE");
    settings.sides[1].disableEditing = true;
    settings.sheetAlignment = TableNameAlignment::Custom;
    settings.customSheets = {{1, 0}, {-1, 1}};
    settings.defaultColumn.ignoreCase = true;
    settings.defaultRows.method = TableRowMethod::Patience;
    settings.sheets[1].columns.insert(QStringLiteral("right-2"), keyColumn());
    settings.sheets[1].useDefaultRows = false;
    QVariantMap map{{QStringLiteral("other"), 1}};
    settings.store(map);
    QCOMPARE(map.value(QStringLiteral("other")).toInt(), 1);
    QCOMPARE(TableSessionSettings::fromMap(map), settings);
}

QTEST_APPLESS_MAIN(TestTableCore)
#include "test_table_core.moc"
