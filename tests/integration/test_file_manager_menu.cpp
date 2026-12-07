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

#include "sessions/file_manager_menu.h"
#include "sessions/reaching_window.h"
#include "sessions/settings_folder.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QSemaphore>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QTimer>
#include <QtTest>

#include <memory>

// --- Version ------------------------------------------------------------
// test_file_manager_menu.cpp 0.4.43

// --- Version history ----------------------------------------------------
// v0.4.43: Compare these files, Compare these folders
// v0.4.42: A neutral host name in the test addresses
// v0.4.41: A neutral server name in the test addresses
// v0.2.36: Select folder / file to compare
// v0.1.20: Network places
// v0.0.19: Initial release
using namespace chrono_compare;

class TestFileManagerMenu : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void other_arguments_are_no_start_from_the_menu();
    void the_pair_opens_the_first_one_left();
    void a_first_one_that_is_gone_is_told_and_forgotten();
    void a_second_one_that_is_gone_is_told();
    void nothing_selected_is_told();
    void a_first_folder_that_became_a_file_is_not_compared();
    void the_program_selects_without_a_window_and_hands_the_pair_over();
    void a_network_place_is_reached_when_it_is_compared();
    void a_network_place_that_is_not_reached_is_told();
    void a_missing_kio_fuse_is_told();
    void a_whole_server_is_told();
    void a_wait_shows_a_window_that_can_be_canceled();
    void a_short_wait_shows_no_window();
    void the_installed_items_have_the_agreed_words();
    void two_folders_given_together_open_the_first_one_left();
    void two_files_given_together_leave_the_remembered_one_alone();
    void two_given_together_with_a_whole_server_are_told();
    void the_items_for_two_have_the_agreed_words_and_kinds();

private:
    QString folder(const QString& name) const;
    QString file(const QString& name) const;
    FileManagerMenu menu(const char* asked, const QString& path) const;
    // Takes the first one and completes the pair; what the person is told.
    QString pair(const char* asked, const QString& path, ProgramStart& start) const;

    // Stands in for kio-fuse.
    PlacePath m_reached;
    QStringList m_asked;
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FirstSelectionStore> m_store;
    QByteArray m_login;
    QByteArray m_data;
    QByteArray m_config;
};

void TestFileManagerMenu::init()
{
    m_login = qgetenv("XDG_RUNTIME_DIR");
    m_data = qgetenv("XDG_DATA_HOME");
    m_config = qgetenv("XDG_CONFIG_HOME");
    m_folder = std::make_unique<QTemporaryDir>();
    qputenv("XDG_RUNTIME_DIR", QFile::encodeName(folder(QStringLiteral("login"))));
    qputenv("XDG_DATA_HOME", QFile::encodeName(folder(QStringLiteral("data"))));
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(folder(QStringLiteral("config"))));
    m_store = std::make_unique<FirstSelectionStore>(FirstSelectionStore::standard(RunningProgram::loginFolder()));
}

void TestFileManagerMenu::cleanup()
{
    const auto putBack = [](const char* name, const QByteArray& value) {
        value.isNull() ? qunsetenv(name) : qputenv(name, value);
    };
    putBack("XDG_RUNTIME_DIR", m_login);
    putBack("XDG_DATA_HOME", m_data);
    putBack("XDG_CONFIG_HOME", m_config);
}

QString TestFileManagerMenu::folder(const QString& name) const
{
    QDir(m_folder->path()).mkpath(name);
    QFile::setPermissions(m_folder->filePath(name), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return m_folder->filePath(name);
}

QString TestFileManagerMenu::file(const QString& name) const
{
    QFile file(m_folder->filePath(name));
    return file.open(QIODevice::WriteOnly) ? file.fileName() : QString();
}

FileManagerMenu TestFileManagerMenu::menu(const char* asked, const QString& path) const
{
    return FileManagerMenu::fromArguments({QLatin1String(asked), path}).value();
}

QString TestFileManagerMenu::pair(const char* asked, const QString& path, ProgramStart& start) const
{
    FileManagerMenu given = menu(asked, path);
    const QString problem = given.takeFirst(*m_store);
    if (!problem.isEmpty()) {
        return problem;
    }
    auto* self = const_cast<TestFileManagerMenu*>(this);
    return given.completePair(start, [self](const QString& address) {
        self->m_asked.append(address);
        return self->m_reached;
    });
}

void TestFileManagerMenu::other_arguments_are_no_start_from_the_menu()
{
    QVERIFY(!FileManagerMenu::fromArguments({}));
    QVERIFY(!FileManagerMenu::fromArguments({QStringLiteral("/a"), QStringLiteral("/b")}));
    QVERIFY(!FileManagerMenu::fromArguments({QStringLiteral("--select-first-folder")}));
    QVERIFY(!FileManagerMenu::fromArguments({QStringLiteral("--select-first-thing"), QStringLiteral("/b")}));
}

void TestFileManagerMenu::the_pair_opens_the_first_one_left()
{
    const QString first = folder(QStringLiteral("Backup"));
    const QString second = folder(QStringLiteral("Now"));
    QCOMPARE(menu("--select-first-folder", first).selectFirst(*m_store), QString());
    QFile written(m_store->menuLink());
    QVERIFY(written.open(QIODevice::ReadOnly));
    QVERIFY(written.readAll().contains("\nName=Compare to \"Backup\"\n"));
    ProgramStart start;
    QCOMPARE(pair("--compare-to-first-folder", second, start), QString());
    QCOMPARE(start.arguments, QStringList({first, second}));
    QVERIFY(!QFileInfo::exists(m_store->menuLink()));
}

void TestFileManagerMenu::a_first_one_that_is_gone_is_told_and_forgotten()
{
    const QString first = file(QStringLiteral("first.txt"));
    QCOMPARE(menu("--select-first-file", first).selectFirst(*m_store), QString());
    QVERIFY(QFile::remove(first));
    ProgramStart start;
    const QString told =
        pair("--compare-to-first-file", file(QStringLiteral("b.txt")), start);
    QVERIFY(told.contains(first));
    QVERIFY(start.arguments.isEmpty());
    QVERIFY(!QFileInfo::exists(m_store->menuLink()));
}

void TestFileManagerMenu::a_second_one_that_is_gone_is_told()
{
    QCOMPARE(menu("--select-first-file", file(QStringLiteral("a.txt"))).selectFirst(*m_store), QString());
    ProgramStart start;
    const QString second = m_folder->filePath(QStringLiteral("gone.txt"));
    QVERIFY(pair("--compare-to-first-file", second, start).contains(second));
}

void TestFileManagerMenu::nothing_selected_is_told()
{
    ProgramStart start;
    QVERIFY(!pair("--compare-to-first-folder", folder(QStringLiteral("a")), start).isEmpty());
    QVERIFY(start.arguments.isEmpty());
}

void TestFileManagerMenu::a_first_folder_that_became_a_file_is_not_compared()
{
    const QString first = folder(QStringLiteral("first"));
    QCOMPARE(menu("--select-first-folder", first).selectFirst(*m_store), QString());
    QVERIFY(QDir().rmdir(first));
    QCOMPARE(file(QStringLiteral("first")), first);
    ProgramStart start;
    QVERIFY(!pair("--compare-to-first-folder", folder(QStringLiteral("b")), start).isEmpty());
}

void TestFileManagerMenu::the_program_selects_without_a_window_and_hands_the_pair_over()
{
    const QString first = folder(QStringLiteral("100% & 'first'"));
    const QString second = folder(QStringLiteral("second"));
    RunningProgram running(RunningProgram::standardSocketPath(settingsFolder()));
    QCOMPARE(running.begin({}), RunningProgram::Role::First);
    QSignalSpy started(&running, &RunningProgram::started);

    QProcess select;
    QElapsedTimer timer;
    timer.start();
    select.start(QStringLiteral(CHRONO_COMPARE_PROGRAM), {QStringLiteral("--select-first-folder"), first});
    QVERIFY(select.waitForFinished(10000));
    qInfo() << "selecting took" << timer.elapsed() << "ms";
    QCOMPARE(select.exitCode(), 0);
    QVERIFY(QFileInfo::exists(m_store->menuLink()));
    QCOMPARE(started.size(), 0);

    QProcess compare;
    compare.start(QStringLiteral(CHRONO_COMPARE_PROGRAM), {QStringLiteral("--compare-to-first-folder"), second});
    QTRY_COMPARE_WITH_TIMEOUT(started.size(), 1, 10000);
    QCOMPARE(started.first().first().value<ProgramStart>().arguments, QStringList({first, second}));
    QTRY_COMPARE_WITH_TIMEOUT(compare.state(), QProcess::NotRunning, 5000);
    QVERIFY(!QFileInfo::exists(m_store->menuLink()));
}

void TestFileManagerMenu::a_network_place_is_reached_when_it_is_compared()
{
    m_asked.clear();
    const QString mounted = folder(QStringLiteral("mounted"));
    const QString local = folder(QStringLiteral("local"));
    m_reached = {.result = PlacePath::Result::Reached, .path = mounted};
    QCOMPARE(menu("--select-first-folder", QStringLiteral("smb://me:secret@server/share/My Folder"))
                 .selectFirst(*m_store),
             QString());
    QFile written(m_store->menuLink());
    QVERIFY(written.open(QIODevice::ReadOnly));
    const QByteArray content = written.readAll();
    QVERIFY(content.contains("\nName=Compare to \"My Folder\"\n"));
    QVERIFY(!content.contains("secret"));
    QVERIFY(m_asked.isEmpty());
    ProgramStart start;
    QCOMPARE(pair("--compare-to-first-folder", local, start), QString());
    QCOMPARE(m_asked, QStringList{QStringLiteral("smb://me@server/share/My%20Folder")});
    QCOMPARE(start.arguments, QStringList({mounted, local}));
}

void TestFileManagerMenu::a_network_place_that_is_not_reached_is_told()
{
    m_reached = {.result = PlacePath::Result::NotReached, .problem = QStringLiteral("server off")};
    QCOMPARE(menu("--select-first-folder", folder(QStringLiteral("a"))).selectFirst(*m_store), QString());
    ProgramStart start;
    QVERIFY(pair("--compare-to-first-folder", QStringLiteral("sftp://host/x"), start).contains(u"server off"));
    QVERIFY(start.arguments.isEmpty());
    QVERIFY(!QFileInfo::exists(m_store->menuLink()));
}

void TestFileManagerMenu::a_missing_kio_fuse_is_told()
{
    m_reached = {.result = PlacePath::Result::NotInstalled};
    QCOMPARE(menu("--select-first-file", QStringLiteral("ftp://host/a.txt")).selectFirst(*m_store), QString());
    ProgramStart start;
    QVERIFY(pair("--compare-to-first-file", file(QStringLiteral("b.txt")), start).contains(u"kio-fuse"));
}

void TestFileManagerMenu::a_whole_server_is_told()
{
    const QString server = QStringLiteral("net://EXAMPLEHOST/");
    QVERIFY(menu("--select-first-folder", server).selectFirst(*m_store).contains(u"examplehost"));
    QVERIFY(!QFileInfo::exists(m_store->menuLink()));
    QCOMPARE(menu("--select-first-folder", folder(QStringLiteral("a"))).selectFirst(*m_store), QString());
    ProgramStart start;
    QVERIFY(pair("--compare-to-first-folder", server, start).contains(u"examplehost"));
    QVERIFY(!QFileInfo::exists(m_store->menuLink()));
}

void TestFileManagerMenu::a_wait_shows_a_window_that_can_be_canceled()
{
    QSemaphore released;
    QTimer looking;
    connect(&looking, &QTimer::timeout, this, [] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            const auto* window = qobject_cast<QProgressDialog*>(widget);
            if (window != nullptr && window->isVisible()) {
                QVERIFY(window->labelText().contains(u"\"a\""));
                window->findChild<QPushButton*>()->click();
                return;
            }
        }
    });
    looking.start(50);
    const std::optional<QString> told = runWithReachingWindow(QStringLiteral("\"a\""), [&released] {
        released.acquire();
        return QString();
    });
    released.release();
    QVERIFY(!told);
    QThreadPool::globalInstance()->waitForDone();
}

void TestFileManagerMenu::a_short_wait_shows_no_window()
{
    QCOMPARE(runWithReachingWindow(QStringLiteral("a"), [] { return QStringLiteral("done"); }).value(),
             QStringLiteral("done"));
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        QVERIFY(!widget->isVisible());
    }
}

void TestFileManagerMenu::the_installed_items_have_the_agreed_words()
{
    for (const auto& [name, words, command] :
         {std::tuple("folder", "Select folder to compare", "--select-first-folder %u"),
          std::tuple("file", "Select file to compare", "--select-first-file %u")}) {
        QFile item(QStringLiteral(CHRONO_COMPARE_PACKAGING) + QStringLiteral("/chrono-compare-select-")
                   + QLatin1String(name) + QStringLiteral(".desktop"));
        QVERIFY(item.open(QIODevice::ReadOnly));
        const QByteArray content = item.readAll();
        QVERIFY(content.contains(QByteArray("\nName=") + words + '\n'));
        QVERIFY(content.contains(QByteArray("\nExec=chrono-compare ") + command + '\n'));
        QVERIFY(content.contains("\nX-KDE-RequiredNumberOfUrls=1\n"));
    }
}

void TestFileManagerMenu::two_folders_given_together_open_the_first_one_left()
{
    const QString first = folder(QStringLiteral("Backup"));
    const QString second = folder(QStringLiteral("Now"));
    std::optional<FileManagerMenu> given = FileManagerMenu::fromArguments(
        {QStringLiteral("--compare-these-folders"), first, second});
    QVERIFY(given);
    QVERIFY(!given->selectsFirst());
    QCOMPARE(given->takeFirst(*m_store), QString());
    ProgramStart start;
    QCOMPARE(given->completePair(start, [](const QString&) { return PlacePath{}; }), QString());
    QCOMPARE(start.arguments, QStringList({first, second}));
}

void TestFileManagerMenu::two_files_given_together_leave_the_remembered_one_alone()
{
    const QString remembered = file(QStringLiteral("remembered.txt"));
    QCOMPARE(menu("--select-first-file", remembered).selectFirst(*m_store), QString());
    const QString first = file(QStringLiteral("a.txt"));
    const QString second = file(QStringLiteral("b.txt"));
    std::optional<FileManagerMenu> given =
        FileManagerMenu::fromArguments({QStringLiteral("--compare-these-files"), first, second});
    QVERIFY(given);
    QCOMPARE(given->takeFirst(*m_store), QString());
    ProgramStart start;
    QCOMPARE(given->completePair(start, [](const QString&) { return PlacePath{}; }), QString());
    QCOMPARE(start.arguments, QStringList({first, second}));
    // "Compare to" still offers the one remembered.
    QVERIFY(QFileInfo::exists(m_store->menuLink()));
    QCOMPARE(pair("--compare-to-first-file", second, start), QString());
    QCOMPARE(start.arguments, QStringList({remembered, second}));
    // A file given where folders are asked for is not compared.
    std::optional<FileManagerMenu> wrong =
        FileManagerMenu::fromArguments({QStringLiteral("--compare-these-folders"), first, second});
    QVERIFY(wrong);
    QVERIFY(!wrong->completePair(start, [](const QString&) { return PlacePath{}; }).isEmpty());
    QVERIFY(!FileManagerMenu::fromArguments({QStringLiteral("--compare-these-things"), first, second}));
}

void TestFileManagerMenu::two_given_together_with_a_whole_server_are_told()
{
    std::optional<FileManagerMenu> given = FileManagerMenu::fromArguments(
        {QStringLiteral("--compare-these-folders"), folder(QStringLiteral("a")), QStringLiteral("net://EXAMPLEHOST/")});
    QVERIFY(given);
    QVERIFY(given->takeFirst(*m_store).contains(u"examplehost"));
}

void TestFileManagerMenu::the_items_for_two_have_the_agreed_words_and_kinds()
{
    QFile single(QStringLiteral(CHRONO_COMPARE_PACKAGING) + QStringLiteral("/chrono-compare-select-file.desktop"));
    QVERIFY(single.open(QIODevice::ReadOnly));
    const QByteArray singleContent = single.readAll();
    const QByteArray protocols = singleContent.mid(singleContent.indexOf("\nX-KDE-Protocols="));
    for (const auto& [name, words, command, kind] :
         {std::tuple("files", "Compare these files", "--compare-these-files %U", "application/octet-stream;"),
          std::tuple("folders", "Compare these folders", "--compare-these-folders %U", "inode/directory;")}) {
        QFile item(QStringLiteral(CHRONO_COMPARE_PACKAGING) + QStringLiteral("/chrono-compare-these-")
                   + QLatin1String(name) + QStringLiteral(".desktop"));
        QVERIFY(item.open(QIODevice::ReadOnly));
        const QByteArray content = item.readAll();
        QVERIFY(content.contains(QByteArray("\nName=") + words + '\n'));
        QVERIFY(content.contains(QByteArray("\nExec=chrono-compare ") + command + '\n'));
        QVERIFY(content.contains(QByteArray("\nMimeType=") + kind + '\n'));
        QVERIFY(content.contains("\nX-KDE-RequiredNumberOfUrls=2\n"));
        QVERIFY(content.contains(protocols.left(protocols.indexOf('\n', 1) + 1)));
    }
}

QTEST_MAIN(TestFileManagerMenu)
#include "test_file_manager_menu.moc"
