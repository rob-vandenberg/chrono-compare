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

#include "sessions/first_selection.h"
#include "sessions/place_address.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

// --- Version ------------------------------------------------------------
// test_first_selection.cpp 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Network places
// v0.0.19: Initial release
using namespace chrono_compare;
using Kind = FirstSelection::Kind;

class TestFirstSelection : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void a_selection_is_a_menu_item_for_its_kind();
    void the_last_selection_replaces_the_one_before();
    void a_taken_selection_is_forgotten();
    void the_other_kind_is_not_taken();
    void every_name_comes_back_and_stays_one_line_data();
    void every_name_comes_back_and_stays_one_line();
    void the_end_of_the_login_forgets_it_and_the_next_login_works();
    void a_file_of_somebody_else_is_left_alone();
    void a_damaged_menu_file_is_no_selection();
    void a_folder_that_cannot_be_written_to_is_told();

private:
    QByteArray content() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FirstSelectionStore> m_store;
};

void TestFirstSelection::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(QDir().mkpath(m_folder->filePath(QStringLiteral("login"))));
    m_store = std::make_unique<FirstSelectionStore>(m_folder->filePath(QStringLiteral("login")),
                                                    m_folder->filePath(QStringLiteral("data/kio/servicemenus")));
}

QByteArray TestFirstSelection::content() const
{
    QFile file(m_store->menuLink());
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void TestFirstSelection::a_selection_is_a_menu_item_for_its_kind()
{
    QCOMPARE(m_store->select({Kind::Folder, QStringLiteral("/data/Backup")}, QStringLiteral("Compare to \"Backup\"")),
             QString());
    QVERIFY(content().contains("\nName=Compare to \"Backup\"\n"));
    QVERIFY(content().contains("\nMimeType=inode/directory;\n"));
    QVERIFY(content().contains("\nX-KDE-RequiredNumberOfUrls=1\n"));
    QVERIFY(content().contains("\nExec=chrono-compare --compare-to-first-folder %u\n"));
    QVERIFY(QFileInfo(m_store->menuLink()).isExecutable());
    QCOMPARE(m_store->select({Kind::File, QStringLiteral("/data/a.txt")}, QStringLiteral("x")), QString());
    QVERIFY(content().contains("\nMimeType=application/octet-stream;\n"));
    QVERIFY(content().contains("\nExec=chrono-compare --compare-to-first-file %u\n"));
}

void TestFirstSelection::the_last_selection_replaces_the_one_before()
{
    QCOMPARE(m_store->select({Kind::File, QStringLiteral("/data/a.txt")}, QStringLiteral("x")), QString());
    QCOMPARE(m_store->select({Kind::Folder, QStringLiteral("/data/b")}, QStringLiteral("x")), QString());
    QVERIFY(!m_store->take(Kind::File));
    QCOMPARE(m_store->take(Kind::Folder).value().address, QStringLiteral("/data/b"));
}

void TestFirstSelection::a_taken_selection_is_forgotten()
{
    QVERIFY(!m_store->take(Kind::Folder));
    QCOMPARE(m_store->select({Kind::Folder, QStringLiteral("/data/b")}, QStringLiteral("x")), QString());
    QVERIFY(m_store->take(Kind::Folder));
    QVERIFY(!m_store->take(Kind::Folder));
    QVERIFY(!QFileInfo::exists(m_store->menuLink()));
}

void TestFirstSelection::the_other_kind_is_not_taken()
{
    QCOMPARE(m_store->select({Kind::Folder, QStringLiteral("/data/b")}, QStringLiteral("x")), QString());
    QVERIFY(!m_store->take(Kind::File));
    QVERIFY(m_store->take(Kind::Folder));
}

void TestFirstSelection::every_name_comes_back_and_stays_one_line_data()
{
    QTest::addColumn<QString>("name");
    QTest::newRow("spaces") << QStringLiteral(" a  b ");
    QTest::newRow("quotes") << QStringLiteral("a'b\"c`d");
    QTest::newRow("percent") << QStringLiteral("100%f %20 %1");
    QTest::newRow("ampersand") << QStringLiteral("a & b && c");
    QTest::newRow("accents") << QString::fromUtf8("\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80");
    QTest::newRow("line break") << QStringLiteral("a\nExec=rm\nb\r\tc");
    QTest::newRow("backslash") << QStringLiteral("a\\nb\\");
    QTest::newRow("shell") << QStringLiteral("$(touch x);$HOME");
}

void TestFirstSelection::every_name_comes_back_and_stays_one_line()
{
    QFETCH(QString, name);
    const QString path = QStringLiteral("/data/") + name;
    QCOMPARE(m_store->select({Kind::File, path}, PlaceAddress::fromArgument(path).name()), QString());
    const QList<QByteArray> lines = content().split('\n');
    qsizetype commands = 0;
    for (const QByteArray& line : lines) {
        commands += line.startsWith("Exec=") ? 1 : 0;
    }
    QCOMPARE(commands, 1);
    QCOMPARE(m_store->take(Kind::File).value().address, path);
}

void TestFirstSelection::the_end_of_the_login_forgets_it_and_the_next_login_works()
{
    QCOMPARE(m_store->select({Kind::Folder, QStringLiteral("/data/b")}, QStringLiteral("x")), QString());
    QVERIFY(QDir(m_folder->filePath(QStringLiteral("login"))).removeRecursively());
    QVERIFY(!QFileInfo::exists(m_store->menuLink()));
    QVERIFY(!m_store->take(Kind::Folder));
    QVERIFY(QDir().mkpath(m_folder->filePath(QStringLiteral("login"))));
    QCOMPARE(m_store->select({Kind::Folder, QStringLiteral("/data/c")}, QStringLiteral("x")), QString());
    QVERIFY(QFileInfo::exists(m_store->menuLink()));
}

void TestFirstSelection::a_file_of_somebody_else_is_left_alone()
{
    QVERIFY(QDir().mkpath(QFileInfo(m_store->menuLink()).path()));
    QFile other(m_store->menuLink());
    QVERIFY(other.open(QIODevice::WriteOnly));
    other.write("mine");
    other.close();
    QVERIFY(!m_store->select({Kind::Folder, QStringLiteral("/data/b")}, QStringLiteral("x")).isEmpty());
    QCOMPARE(content(), QByteArray("mine"));
}

void TestFirstSelection::a_damaged_menu_file_is_no_selection()
{
    QFile file(m_store->menuFile());
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray("X-Chrono-Compare-Kind=folder\nX-Chrono-Compare-Path=\n\xff"));
    file.close();
    QVERIFY(!m_store->take(Kind::Folder));
}

void TestFirstSelection::a_folder_that_cannot_be_written_to_is_told()
{
    const FirstSelectionStore none(QString(), m_folder->path());
    QVERIFY(!none.select({Kind::Folder, QStringLiteral("/data/b")}, QStringLiteral("x")).isEmpty());
    const FirstSelectionStore missing(m_folder->filePath(QStringLiteral("missing")), m_folder->path());
    QVERIFY(!missing.select({Kind::Folder, QStringLiteral("/data/b")}, QStringLiteral("x")).isEmpty());
}

QTEST_GUILESS_MAIN(TestFirstSelection)
#include "test_first_selection.moc"
