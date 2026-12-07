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

#include "app_setup.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "tablecompare/table_compare_view.h"
#include "textcompare/text_compare_command_ids.h"

#include <QApplication>
#include <QFile>
#include <QPointer>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_table_background.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Initial release

using namespace chrono_compare;

namespace text = chrono_compare::text_command_ids;

namespace {

constexpr int rowCount = 100000;
constexpr int needleRow = 90000;

// A price list as people keep them; one name is the one to find.
QByteArray largeTable()
{
    QByteArray bytes = "Id,Name,Price\r\n";
    for (int row = 1; row <= rowCount; ++row) {
        const QByteArray name = row == needleRow ? "needle" : "item" + QByteArray::number(row);
        bytes += QByteArray::number(row) + ',' + name + ',' + QByteArray::number(row % 97) + ".50\r\n";
    }
    return bytes;
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("missing");
}

} // namespace

// Find, Replace All and Sort work on another thread, and the window stays usable meanwhile.
class TestTableBackground : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void find_replace_all_and_sort_give_the_right_result_on_a_large_table();
    void closing_the_tab_while_replace_all_runs_changes_nothing();
    void closing_the_tab_while_sort_runs_changes_nothing();

private:
    QString cell(TableSide side, int row, int column) const;
    void closeAndCheck();

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow* m_window = nullptr;
    TableCompareView* m_view = nullptr;
    QString m_left;
    QString m_right;
    QByteArray m_bytes;
};

void TestTableBackground::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
    m_bytes = largeTable();
}

void TestTableBackground::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_manager = std::make_unique<WindowManager>(m_folder->filePath(QStringLiteral("settings.ini")));
    m_window = m_manager->openWindow();
    for (QString* path : {&m_left, &m_right}) {
        QFile file(m_folder->filePath(path == &m_left ? QStringLiteral("left.csv") : QStringLiteral("right.csv")));
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write(m_bytes) == m_bytes.size());
        *path = file.fileName();
    }
    const SessionRecord record{.type = SessionType::TableCompare, .paths = {m_left, m_right}};
    m_view = qobject_cast<TableCompareView*>(
        m_manager->openSession(record, SessionOrigin::Home, m_window->currentView()));
    QVERIFY(m_view != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(m_view->session().isCurrent(), 8000);
    QCOMPARE(m_view->display().rowCount(), rowCount);
    m_view->cursor().select(TableSide::Left, 0, 0, TableCursor::Selection::Cells);
}

void TestTableBackground::cleanup()
{
    m_manager.reset();
}

QString TestTableBackground::cell(TableSide side, int row, int column) const
{
    const TableDisplay& display = m_view->display();
    return m_view->session().cell(side, display.sheet(), display.fileRow(side, row), display.fileColumn(side, column));
}

void TestTableBackground::find_replace_all_and_sort_give_the_right_result_on_a_large_table()
{
    TableFindRequest request;
    request.search.text = QStringLiteral("needle");
    request.search.wholeWords = true;
    request.replaceWith = QStringLiteral("pin");
    m_view->finder().setRequest(request);

    m_view->finder().find(true);
    // Until it is done, the table is not edited and nothing else is searched.
    QVERIFY(!m_view->editor().canEdit());
    QVERIFY(!m_view->commandState(text::findNext)->enabled);
    QVERIFY(!m_view->commandState(text::replace)->enabled);
    QTRY_COMPARE(m_view->cursor().text(), QStringLiteral("needle"));
    QCOMPARE(m_view->cursor().row(), needleRow - 1);
    QVERIFY(m_view->editor().canEdit());

    QSignalSpy messages(&m_view->finder(), &TableFinder::message);
    m_view->finder().replaceAll();
    QVERIFY(m_view->session().isWorking());
    QTRY_COMPARE(messages.count(), 1);
    QCOMPARE(messages.at(0).at(0).toString(), QStringLiteral("2 cell(s) were changed."));
    QCOMPARE(cell(TableSide::Left, needleRow - 1, 1), QStringLiteral("pin"));
    QCOMPARE(cell(TableSide::Right, needleRow - 1, 1), QStringLiteral("pin"));
    m_view->runCommand(text::undo, false);
    QCOMPARE(cell(TableSide::Right, needleRow - 1, 1), QStringLiteral("needle"));
    m_view->runCommand(text::undo, false);
    QVERIFY(!m_view->isModified());

    QTRY_VERIFY(m_view->session().isCurrent());
    m_view->cursor().select(TableSide::Left, 0, 0, TableCursor::Selection::Cells);
    m_view->editor().sort({0, true});
    QVERIFY(m_view->session().isWorking());
    QTRY_VERIFY(!m_view->session().isWorking());
    const TableSheet& sheet = m_view->session().document(TableSide::Left).sheet(0);
    QCOMPARE(sheet.cells(1).value(0), QString::number(rowCount));
    QCOMPARE(sheet.cells(rowCount).value(0), QStringLiteral("1"));
    m_view->runCommand(text::undo, false);
    QVERIFY(!m_view->isModified());
}

void TestTableBackground::closeAndCheck()
{
    QPointer<TableCompareView> view = m_view;
    m_window->close();
    QTRY_VERIFY(view.isNull());
    QCOMPARE(readFile(m_left), m_bytes);
    QCOMPARE(readFile(m_right), m_bytes);
}

void TestTableBackground::closing_the_tab_while_replace_all_runs_changes_nothing()
{
    TableFindRequest request;
    request.search.text = QStringLiteral("item");
    request.replaceWith = QStringLiteral("thing");
    m_view->finder().setRequest(request);
    m_view->finder().replaceAll();
    QVERIFY(m_view->session().isWorking());
    closeAndCheck();
}

void TestTableBackground::closing_the_tab_while_sort_runs_changes_nothing()
{
    m_view->editor().sort({1, true});
    QVERIFY(m_view->session().isWorking());
    closeAndCheck();
}

QTEST_MAIN(TestTableBackground)
#include "test_table_background.moc"
