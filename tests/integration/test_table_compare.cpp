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

#include "app_setup.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "sessions/session_settings_dialog.h"
#include "tablecompare/table_column_dialog.h"
#include "tablecompare/table_command_ids.h"
#include "tablecompare/table_compare_view.h"
#include "tablecompare/table_grid.h"
#include "tablecompare/table_look.h"
#include "tablecompare/table_settings_tabs.h"
#include "tablecompare/table_sheet_tabs.h"
#include "tablecompare/table_side_panel.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QLineEdit>
#include <QComboBox>
#include <QFile>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_table_compare.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Find, Replace All and Sort finish on another thread
// v0.2.29: Spreadsheets
// v0.2.27: Initial release

using namespace chrono_compare;

namespace ids = chrono_compare::table_command_ids;
namespace text = chrono_compare::text_command_ids;

namespace {

const QByteArray leftBytes = "Id,Name,Price\r\n1,apple,1.50\r\n2,pear,2.00\r\n3,plum,3.10\r\n4,grape,4.00\r\n";
const QByteArray rightBytes = "Id,Name,Price\r\n1,apple,1.50\r\n3,plum,3.20\r\n4,grape,4.0\r\n5,fig,5.00\r\n";

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("missing");
}

} // namespace

class TestTableCompare : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void two_files_are_compared_and_the_differences_visited();
    void typing_changes_a_cell_and_is_saved_and_undone();
    void rows_are_copied_to_the_other_side_both_ways();
    void a_file_that_is_not_there_is_made_by_copying_all_rows();
    void cells_go_over_the_clipboard_and_to_the_other_side();
    void rows_and_columns_are_inserted_deleted_and_sorted();
    void the_filters_show_the_rows_they_name();
    void cells_are_found_and_replaced();
    void rows_are_aligned_by_hand();
    void the_tables_of_web_pages_are_tabs();
    void the_sheets_of_spreadsheets_are_tabs();
    void the_settings_go_through_the_dialog();
    void a_binary_file_fails_only_itself();
    void enter_in_the_box_of_a_clipboard_pane_keeps_it();
    void closing_saves_what_was_edited_and_the_tab_goes();
    void swapped_sides_keep_their_edits_and_keys();

private:
    void openFiles(const QString& left, const QString& right);
    void waitCurrent() { QTRY_VERIFY(m_view->session().isCurrent()); }
    QString write(const QString& name, const QByteArray& bytes) const;
    QString cell(TableSide side, int row, int column) const;
    void run(const QString& id) { m_view->runCommand(id, false); }
    void select(TableSide side, int row, int column);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow* m_window = nullptr;
    TableCompareView* m_view = nullptr;
    QString m_left;
    QString m_right;
};

void TestTableCompare::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

QString TestTableCompare::write(const QString& name, const QByteArray& bytes) const
{
    QFile file(m_folder->filePath(name));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? file.fileName() : QString();
}

void TestTableCompare::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_manager = std::make_unique<WindowManager>(m_folder->filePath(QStringLiteral("settings.ini")));
    m_window = m_manager->openWindow();
    m_left = write(QStringLiteral("left.csv"), leftBytes);
    m_right = write(QStringLiteral("right.csv"), rightBytes);
    openFiles(m_left, m_right);
}

void TestTableCompare::cleanup()
{
    m_manager.reset();
}

void TestTableCompare::openFiles(const QString& left, const QString& right)
{
    const SessionRecord record{.type = SessionType::TableCompare, .paths = {left, right}};
    m_view = qobject_cast<TableCompareView*>(
        m_manager->openSession(record, SessionOrigin::Home, m_window->currentView()));
    QVERIFY(m_view != nullptr);
    waitCurrent();
}

QString TestTableCompare::cell(TableSide side, int row, int column) const
{
    const TableDisplay& display = m_view->display();
    return m_view->session().cell(side, display.sheet(), display.fileRow(side, row), display.fileColumn(side, column));
}

void TestTableCompare::select(TableSide side, int row, int column)
{
    m_view->cursor().select(side, row, column, TableCursor::Selection::Cells);
    m_view->grid(side).setFocus();
}

void TestTableCompare::two_files_are_compared_and_the_differences_visited()
{
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("4 difference row(s)"));
    QCOMPARE(m_view->display().columnName(TableSide::Left, 1), QStringLiteral("Name"));
    QCOMPARE(m_view->display().rowCount(), 5);
    run(ids::nextRow);
    QCOMPARE(m_view->cursor().row(), 1);
    run(ids::nextCell);
    QCOMPARE(m_view->cursor().row(), 1);
    select(TableSide::Left, 2, 0);
    run(ids::nextCell);
    QCOMPARE(m_view->cursor().column(), 2);
    QCOMPARE(m_view->statusTexts().at(1).text, QStringLiteral("Important Difference"));
    run(ids::nextCell);
    QCOMPARE(m_view->statusTexts().at(1).text, QStringLiteral("Unimportant Difference"));
    run(ids::nextRow);
    run(ids::nextRow);
    QCOMPARE(m_view->messageText(), QStringLiteral("No more differences were found."));
    QVERIFY(!m_view->commandState(text::report).has_value() || !m_view->commandState(text::report)->enabled);
}

void TestTableCompare::typing_changes_a_cell_and_is_saved_and_undone()
{
    select(TableSide::Left, 0, 1);
    TableGrid& grid = m_view->grid(TableSide::Left);
    QTest::keyClick(&grid, Qt::Key_B);
    auto* edit = grid.findChild<QPlainTextEdit*>();
    QVERIFY(edit != nullptr && grid.isEditing());
    QTest::keyClicks(edit, QStringLiteral("an, ana"));
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(cell(TableSide::Left, 0, 1), QStringLiteral("ban, ana"));
    QCOMPARE(m_view->cursor().row(), 1);
    waitCurrent();
    run(text::saveFile);
    QTRY_VERIFY(!m_view->isModified());
    QCOMPARE(readFile(m_left), QByteArray(leftBytes).replace("apple", "\"ban, ana\""));
    run(text::undo);
    QCOMPARE(cell(TableSide::Left, 0, 1), QStringLiteral("apple"));
    QVERIFY(m_view->isModified());
    run(text::redo);
    QVERIFY(!m_view->isModified());
    // Escape leaves the cell as it was.
    select(TableSide::Left, 1, 1);
    run(ids::modify);
    QTest::keyClicks(edit, QStringLiteral("gone"));
    QTest::keyClick(edit, Qt::Key_Escape);
    QCOMPARE(cell(TableSide::Left, 1, 1), QStringLiteral("pear"));
}

void TestTableCompare::rows_are_copied_to_the_other_side_both_ways()
{
    select(TableSide::Left, 0, 0);
    run(text::selectAll);
    run(text::copyToSide);
    waitCurrent();
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("0 difference row(s)"));
    run(text::saveFile);
    select(TableSide::Right, 0, 0);
    run(text::saveFile);
    QTRY_VERIFY(!m_view->isModified());
    QCOMPARE(readFile(m_right), leftBytes);
    run(text::undo);
    waitCurrent();
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("4 difference row(s)"));
    // A single orphan goes to the place it has on its own side.
    select(TableSide::Right, 4, 0);
    run(text::copyToSide);
    waitCurrent();
    QCOMPARE(cell(TableSide::Left, 4, 1), QStringLiteral("fig"));
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("3 difference row(s)"));
}

void TestTableCompare::a_file_that_is_not_there_is_made_by_copying_all_rows()
{
    const QString path = m_folder->filePath(QStringLiteral("new.csv"));
    openFiles(m_left, path);
    select(TableSide::Left, 0, 0);
    run(text::selectAll);
    run(text::copyToSide);
    select(TableSide::Right, 0, 0);
    run(text::saveFile);
    QTRY_VERIFY(!m_view->isModified());
    QCOMPARE(readFile(path), leftBytes);
}

void TestTableCompare::cells_go_over_the_clipboard_and_to_the_other_side()
{
    select(TableSide::Left, 2, 2);
    run(ids::copyCellToSide);
    QCOMPARE(cell(TableSide::Right, 2, 2), QStringLiteral("3.10"));
    select(TableSide::Left, 0, 1);
    m_view->cursor().moveTo(1, 2, true);
    run(text::copy);
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("apple\t1.50\npear\t2.00\n"));
    select(TableSide::Left, 2, 1);
    run(text::paste);
    QCOMPARE(cell(TableSide::Left, 2, 1), QStringLiteral("apple"));
    QCOMPARE(cell(TableSide::Left, 3, 2), QStringLiteral("2.00"));
    run(text::deleteSelection);
    QCOMPARE(cell(TableSide::Left, 2, 1), QString());
    run(text::undo);
    run(text::undo);
    QCOMPARE(cell(TableSide::Left, 2, 1), QStringLiteral("plum"));
}

void TestTableCompare::rows_and_columns_are_inserted_deleted_and_sorted()
{
    const auto rowsOf = [this](TableSide side) {
        QByteArray bytes;
        for (const TableRow& row : m_view->session().document(side).sheet(0).rows) {
            bytes += row.text.toUtf8() + ';';
        }
        return bytes;
    };
    select(TableSide::Left, 0, 0);
    run(ids::insertRowAfter);
    QCOMPARE(rowsOf(TableSide::Left), "Id,Name,Price;1,apple,1.50;,,;2,pear,2.00;3,plum,3.10;4,grape,4.00;");
    run(text::undo);
    select(TableSide::Left, 1, 0);
    run(ids::deleteRow);
    QCOMPARE(rowsOf(TableSide::Left), "Id,Name,Price;1,apple,1.50;3,plum,3.10;4,grape,4.00;");
    run(text::undo);
    waitCurrent();
    select(TableSide::Left, 0, 1);
    run(ids::deleteColumn);
    QCOMPARE(rowsOf(TableSide::Left), "Id,Price;1,1.50;2,2.00;3,3.10;4,4.00;");
    run(text::undo);
    waitCurrent();
    select(TableSide::Left, 0, 0);
    run(ids::insertColumnAfter);
    QCOMPARE(rowsOf(TableSide::Left), "Id,,Name,Price;1,,apple,1.50;2,,pear,2.00;3,,plum,3.10;4,,grape,4.00;");
    run(text::undo);
    waitCurrent();
    select(TableSide::Left, 0, 1);
    m_view->editor().sort({1, true});
    QTRY_VERIFY(!m_view->session().isWorking());
    QCOMPARE(rowsOf(TableSide::Left), "Id,Name,Price;3,plum,3.10;2,pear,2.00;4,grape,4.00;1,apple,1.50;");
    run(text::undo);
    QVERIFY(!m_view->isModified());
}

void TestTableCompare::the_filters_show_the_rows_they_name()
{
    run(text::showDifferences);
    QCOMPARE(m_view->display().rowCount(), 4);
    run(text::ignoreUnimportant);
    QCOMPARE(m_view->display().rowCount(), 3);
    run(text::showSame);
    QCOMPARE(m_view->display().rowCount(), 2);
    run(text::showAll);
    run(ids::hideSameColumns);
    QCOMPARE(m_view->display().columnCount(), 1);
    QCOMPARE(m_view->display().columnName(TableSide::Left, 0), QStringLiteral("Price"));
    run(text::overUnder);
    run(ids::resizeColumns);
    run(text::increaseFont);
    QVERIFY(!m_view->grid(TableSide::Left).grab().isNull());
}

void TestTableCompare::cells_are_found_and_replaced()
{
    TableFindRequest request;
    request.search.text = QStringLiteral("p(l|e)");
    request.search.regularExpression = true;
    request.replaceWith = QStringLiteral("P$1");
    m_view->finder().setRequest(request);
    select(TableSide::Left, 0, 0);
    m_view->finder().find(true);
    QTRY_COMPARE(m_view->cursor().text(), QStringLiteral("apple"));
    m_view->finder().find(true);
    QTRY_COMPARE(m_view->cursor().text(), QStringLiteral("pear"));
    QSignalSpy messages(&m_view->finder(), &TableFinder::message);
    m_view->finder().replaceAll();
    QTRY_COMPARE(messages.count(), 1);
    QCOMPARE(messages.at(0).at(0).toString(), QStringLiteral("7 cell(s) were changed."));
    QCOMPARE(cell(TableSide::Left, 0, 1), QStringLiteral("apPle"));
    QCOMPARE(m_view->session().cell(TableSide::Right, 0, 2, 1), QStringLiteral("Plum"));
    run(text::undo);
    run(text::undo);
    QVERIFY(!m_view->isModified());
}

void TestTableCompare::rows_are_aligned_by_hand()
{
    select(TableSide::Left, 1, 0);
    run(text::alignWith);
    QVERIFY(!m_view->messageText().isEmpty());
    const int target = m_view->display().displayRowOf(TableSide::Right, 4);
    emit m_view->grid(TableSide::Right).rowClicked(target);
    waitCurrent();
    const int row = m_view->display().displayRowOf(TableSide::Left, 2);
    QCOMPARE(m_view->display().fileRow(TableSide::Right, row), 4);
}

void TestTableCompare::the_tables_of_web_pages_are_tabs()
{
    const QByteArray page = "<html><table><tr><td>1</td><td>a</td></tr></table>"
                            "<table><caption>Two</caption><tr><td>%</td></tr></table></html>";
    const QString left = write(QStringLiteral("left.html"), page);
    const QString right = write(QStringLiteral("right.html"), QByteArray(page).replace("%", "x"));
    openFiles(left, right);
    QCOMPARE(m_view->sheetTabs().count(), 2);
    QCOMPARE(m_view->sheetTabs().tabText(1), QStringLiteral("Two"));
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("0 difference row(s)"));
    run(ids::nextSheet);
    QCOMPARE(m_view->display().sheet(), 1);
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("1 difference row(s)"));
    QVERIFY(!m_view->commandState(ids::modify)->enabled);
    QVERIFY(m_view->grid(TableSide::Left).statusText().contains(QStringLiteral("Editing disabled")));
}

void TestTableCompare::the_sheets_of_spreadsheets_are_tabs()
{
    const QString left = m_folder->filePath(QStringLiteral("left.xlsx"));
    const QString right = m_folder->filePath(QStringLiteral("right.ods"));
    QVERIFY(spreadsheet_files::writeZip(
        left, spreadsheet_files::xlsxParts({{"One", "<row><c><v>1</v></c></row>"}, {"Two", "<row><c><v>2</v></c></row>"}})));
    const auto sheet = [](const QByteArray& name, const QByteArray& value) {
        return "<table:table table:name=\"" + name + "\"><table:table-row><table:table-cell><text:p>" + value
            + "</text:p></table:table-cell></table:table-row></table:table>";
    };
    QVERIFY(spreadsheet_files::writeZip(right, spreadsheet_files::odsParts(sheet("One", "1") + sheet("Two", "3"))));
    openFiles(left, right);
    QCOMPARE(m_view->sheetTabs().count(), 2);
    QCOMPARE(m_view->sheetTabs().tabText(1), QStringLiteral("Two"));
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("0 difference row(s)"));
    run(ids::nextSheet);
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("1 difference row(s)"));
    QCOMPARE(cell(TableSide::Right, 0, 0), QStringLiteral("3"));
    QVERIFY(!m_view->commandState(ids::modify)->enabled);
    QVERIFY(m_view->grid(TableSide::Left).statusText().contains(QStringLiteral("Editing disabled")));
}

void TestTableCompare::the_settings_go_through_the_dialog()
{
    std::unique_ptr<QWidget> owner = std::make_unique<QWidget>();
    SessionRecord record = m_view->sessionRecord();
    SessionSettingsTabs tabs(createTableSettingsTabs(), owner.get());
    tabs.load(record);
    auto* dialog = new TableColumnDialog({.numericTolerance = 0.25}, {}, true, owner.get());
    TableColumnHandling handling = dialog->handling();
    QCOMPARE(handling.numericTolerance, 0.25);
    tabs.store(record);
    QCOMPARE(TableSessionSettings::fromMap(record.settings), m_view->session().settings());
    TableSessionSettings settings = m_view->session().settings();
    settings.defaultColumn.numericTolerance = 0.25;
    settings.store(record.settings);
    tabs.load(record);
    tabs.store(record);
    m_view->applyRecord(record);
    waitCurrent();
    // 3.10 and 3.20 are alike now.
    run(text::ignoreUnimportant);
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("2 difference row(s)"));
}

void TestTableCompare::a_binary_file_fails_only_itself()
{
    const QString binary = write(QStringLiteral("broken.csv"), QByteArray("\x7f" "ELF\0\1\0\2\0", 9).repeated(200));
    openFiles(m_left, binary);
    QVERIFY(!m_view->panel(TableSide::Right).infoText().isEmpty());
    QCOMPARE(m_view->display().rowCount(), 4);
    QVERIFY(!m_view->session().canEdit(TableSide::Right));
}

void TestTableCompare::enter_in_the_box_of_a_clipboard_pane_keeps_it()
{
    QApplication::clipboard()->setText(QStringLiteral("x,y\n1,2\n"));
    emit m_view->panel(TableSide::Left).openClipboardClicked();
    waitCurrent();
    QCOMPARE(cell(TableSide::Left, 0, 0), QStringLiteral("1"));
    auto* box = m_view->panel(TableSide::Left).findChild<QComboBox*>();
    QVERIFY(box != nullptr && box->lineEdit() != nullptr);
    QTest::keyClick(box->lineEdit(), Qt::Key_Return);
    waitCurrent();
    QCOMPARE(cell(TableSide::Left, 0, 0), QStringLiteral("1"));
}

void TestTableCompare::closing_saves_what_was_edited_and_the_tab_goes()
{
    QVERIFY(m_view->editor().setCell(0, 1, QStringLiteral("cherry")));
    QTimer::singleShot(20, this, [] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            box->button(QMessageBox::Save)->click();
        }
    });
    QPointer<TableCompareView> view = m_view;
    m_window->close();
    QTRY_VERIFY(view.isNull() || !view->isModified());
    QCOMPARE(readFile(m_left), QByteArray(leftBytes).replace("apple", "cherry"));
}

void TestTableCompare::swapped_sides_keep_their_edits_and_keys()
{
    TableSessionSettings settings = m_view->session().settings();
    settings.sheets[0].columns.insert(QStringLiteral("left-0"), {.key = true});
    m_view->session().setSettings(settings);
    waitCurrent();
    QVERIFY(m_view->editor().setCell(0, 1, QStringLiteral("cherry")));
    run(text::swapSides);
    waitCurrent();
    QCOMPARE(cell(TableSide::Right, 0, 1), QStringLiteral("cherry"));
    QVERIFY(m_view->session().isModified(TableSide::Right));
    QVERIFY(m_view->session().settings().sheets.value(0).columns.value(QStringLiteral("left-0")).key);
    run(text::undo);
    QCOMPARE(cell(TableSide::Right, 0, 1), QStringLiteral("apple"));
}

QTEST_MAIN(TestTableCompare)
#include "test_table_compare.moc"
