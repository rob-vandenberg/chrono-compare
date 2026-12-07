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
#include "folders/folder_command_ids.h"
#include "folders/folder_file_operations.h"
#include "folders/folder_log_panel.h"
#include "foldersync/folder_sync_view.h"
#include "foldersync/sync_command_ids.h"
#include "foldersync/sync_panel.h"
#include "foldersync/sync_session_record.h"
#include "foldersync/sync_settings_tabs.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_folder_sync_view.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Prompts, and what was confirmed
// v0.0.13: Initial release

using namespace chrono_compare;
using namespace chrono_compare::folders;
using foldersync::SyncAction;
using foldersync::SyncPreset;
namespace ids = folder_command_ids;
namespace own = sync_command_ids;

class TestFolderSyncView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup() { m_manager.reset(); }
    void the_preview_shows_what_will_happen();
    void a_choice_for_one_file_is_carried_out();
    void another_operation_waits_to_be_accepted();
    void sync_now_asks_and_synchronizes();
    void a_prompt_is_asked_when_only_prompts_are_left();
    void what_was_confirmed_is_done_though_the_lines_changed();
    void the_session_is_kept();

private:
    void write(const QString& name, const QByteArray& text, int minutes = 0);
    QByteArray read(const QString& name) const;
    const FolderNode* node(const QString& name) const;
    void answer(const std::function<void(QDialog*)>& first, const std::function<void(QDialog*)>& second = {});
    void select(const QString& name);
    QStringList names() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    FolderSyncView* m_view = nullptr;
};

void TestFolderSyncView::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

void TestFolderSyncView::write(const QString& name, const QByteArray& text, int minutes)
{
    const QFileInfo info(m_folder->filePath(name));
    QVERIFY(QDir().mkpath(info.absolutePath()));
    QFile file(info.filePath());
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
    file.flush();
    QVERIFY(file.setFileTime(QDateTime(QDate(2026, 11, 25), QTime(3, 0)).addSecs(60 * minutes),
                             QFileDevice::FileModificationTime));
}

QByteArray TestFolderSyncView::read(const QString& name) const
{
    QFile file(m_folder->filePath(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void TestFolderSyncView::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    write(QStringLiteral("left/sub/nested.txt"), "left nested");
    write(QStringLiteral("right/sub/nested.txt"), "right");
    write(QStringLiteral("left/newer.txt"), "new text", 5);
    write(QStringLiteral("right/newer.txt"), "old");
    write(QStringLiteral("left/same.txt"), "same");
    write(QStringLiteral("right/same.txt"), "same");
    write(QStringLiteral("left/only-left.txt"), "left");
    write(QStringLiteral("right/only-right.txt"), "right");
    m_manager = std::make_unique<WindowManager>(m_folder->filePath(QStringLiteral("settings.ini")));
    MainWindow* window = m_manager->openWindow();
    window->resize(1260, 655);
    SessionRecord record;
    record.type = SessionType::FolderSync;
    record.paths = {m_folder->filePath(QStringLiteral("left")), m_folder->filePath(QStringLiteral("right"))};
    m_view = dynamic_cast<FolderSyncView*>(
        m_manager->openSession(record, SessionOrigin::Home, window->currentView()));
    QVERIFY(m_view != nullptr);
    QTRY_VERIFY(m_view->canSync() && m_view->selection().currentRow() == 0);
}

QStringList TestFolderSyncView::names() const
{
    QStringList result;
    for (const FolderRow& row : m_view->model().rows()) {
        result.append(row.node->anyEntry().name);
    }
    return result;
}

const FolderNode* TestFolderSyncView::node(const QString& name) const
{
    const qsizetype row = names().indexOf(name);
    return row < 0 ? nullptr : m_view->model().row(static_cast<int>(row)).node;
}

void TestFolderSyncView::select(const QString& name)
{
    m_view->selection().select(static_cast<int>(names().indexOf(name)), {true, true});
    QTRY_VERIFY(m_view->commandState(own::leaveAlone)->enabled);
}

void TestFolderSyncView::the_preview_shows_what_will_happen()
{
    // What is the same takes no part; the folder is open.
    QCOMPARE(names(), (QStringList{QStringLiteral("sub"), QStringLiteral("nested.txt"), QStringLiteral("newer.txt"),
                                   QStringLiteral("only-left.txt"), QStringLiteral("only-right.txt")}));
    QCOMPARE(m_view->plan().actionOf(node(QStringLiteral("newer.txt"))), SyncAction::CopyToRight);
    QCOMPARE(m_view->plan().actionOf(node(QStringLiteral("only-right.txt"))), SyncAction::CopyToLeft);
    QCOMPARE(m_view->plan().actionOf(node(QStringLiteral("nested.txt"))), SyncAction::Prompt);
    QVERIFY(m_view->title().startsWith(QStringLiteral("Update: ")));
    QVERIFY(m_view->runCommand(own::nextConflict, false));
    QCOMPARE(m_view->selection().currentNode(), node(QStringLiteral("nested.txt")));
    QVERIFY(m_view->runCommand(ids::suppressFilters, true));
    QTRY_VERIFY(names().contains(QStringLiteral("same.txt")));
    // A key that deletes in Folder Compare does nothing here.
    QTest::keyClick(&m_view->display().tree(), Qt::Key_Delete);
    QVERIFY(QApplication::activeModalWidget() == nullptr);
}

void TestFolderSyncView::a_choice_for_one_file_is_carried_out()
{
    select(QStringLiteral("nested.txt"));
    QVERIFY(m_view->runCommand(own::copyRightToLeft, true));
    QCOMPARE(m_view->plan().totals().prompts, 0U);
    QVERIFY(m_view->commandState(own::copyRightToLeft)->checked);
    select(QStringLiteral("only-left.txt"));
    QTRY_VERIFY(!m_view->commandState(own::copyRightToLeft)->enabled);
    QVERIFY(m_view->runCommand(own::leaveAlone, true));
    QCOMPARE(m_view->plan().totals().copiesToRight, 1U);
}

void TestFolderSyncView::another_operation_waits_to_be_accepted()
{
    auto* operations = m_view->panel().findChild<QComboBox*>();
    operations->setCurrentIndex(operations->findData(static_cast<int>(SyncPreset::MirrorToRight)));
    emit operations->activated(operations->currentIndex());
    QVERIFY(!m_view->canSync());
    QCOMPARE(presetOf(m_view->syncSettings().rules), SyncPreset::UpdateBoth);
    emit m_view->panel().accepted();
    QCOMPARE(presetOf(m_view->syncSettings().rules), SyncPreset::MirrorToRight);
    QTRY_VERIFY(m_view->canSync());
    QCOMPARE(m_view->plan().totals().deletesRight, 1U);
    QVERIFY(m_view->title().startsWith(QStringLiteral("Mirror: ")));
}

void TestFolderSyncView::sync_now_asks_and_synchronizes()
{
    bool asked = false;
    answer([&asked](QDialog* dialog) {
        asked = true;
        dialog->accept();
    }, [](QDialog* dialog) { dialog->accept(); }); // left alone
    QVERIFY(m_view->runCommand(own::runSync, false));
    QVERIFY(asked);
    QTRY_COMPARE(read(QStringLiteral("right/newer.txt")), QByteArray("new text"));
    QTRY_COMPARE(names(), (QStringList{QStringLiteral("sub"), QStringLiteral("nested.txt")}));
    QCOMPARE(read(QStringLiteral("left/only-right.txt")), QByteArray("right"));
    QCOMPARE(read(QStringLiteral("left/sub/nested.txt")), QByteArray("left nested"));
    QTRY_VERIFY(!FileOperationRequests::instance()->isRunning(m_view));
    QVERIFY(m_view->canSync()); // the prompt is left
    QVERIFY(m_view->logPanel().lines().join(QLatin1Char('\n')).contains(QStringLiteral("Left alone: ")));
}

// The windows that a command opens one after the other.
void TestFolderSyncView::answer(const std::function<void(QDialog*)>& first,
                                const std::function<void(QDialog*)>& second)
{
    QTimer::singleShot(0, this, [this, first, second] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (dialog == nullptr) {
            return;
        }
        first(dialog);
        if (second) {
            answer(second);
        }
    });
}

void TestFolderSyncView::a_prompt_is_asked_when_only_prompts_are_left()
{
    for (const char* name : {"newer.txt", "only-left.txt", "only-right.txt"}) {
        QFile::remove(m_folder->filePath(QStringLiteral("left/") + QLatin1String(name)));
        QFile::remove(m_folder->filePath(QStringLiteral("right/") + QLatin1String(name)));
    }
    m_view->runCommand(ids::refresh, false);
    QTRY_VERIFY(m_view->canSync() && m_view->plan().totals().doesNothing());
    answer([](QDialog* dialog) { dialog->accept(); },
           [](QDialog* dialog) { dialog->findChildren<QPushButton*>().first()->click(); });
    QVERIFY(m_view->runCommand(own::runSync, false));
    QTRY_COMPARE(read(QStringLiteral("right/sub/nested.txt")), QByteArray("left nested"));
}

void TestFolderSyncView::what_was_confirmed_is_done_though_the_lines_changed()
{
    answer([this](QDialog* dialog) {
        // While the question is open the folders are read again: there is more now, which nobody agreed to.
        write(QStringLiteral("left/late.txt"), "late");
        m_view->comparison().refreshAll();
        QTRY_VERIFY(m_view->plan().totals().copiesToRight == 3);
        dialog->accept();
    }, [](QDialog* dialog) { dialog->accept(); });
    QVERIFY(m_view->runCommand(own::runSync, false));
    QTRY_COMPARE(read(QStringLiteral("right/newer.txt")), QByteArray("new text"));
    QTRY_VERIFY(!FileOperationRequests::instance()->isRunning(m_view));
    QVERIFY(!QFile::exists(m_folder->filePath(QStringLiteral("right/late.txt"))));
}

void TestFolderSyncView::the_session_is_kept()
{
    SessionRecord record = m_view->sessionRecord();
    foldersync::SyncSettings sync = syncSettingsOf(record);
    sync.rules = foldersync::rulesOf(SyncPreset::MirrorToLeft);
    sync.useTrash = true;
    storeSyncSettings(sync, record);
    SessionRecord stored = record;
    const std::unique_ptr<SessionSettingsTabs> tabs(createSyncSettingsTabs());
    tabs->showSpecs();
    tabs->load(record);
    tabs->store(stored);
    QCOMPARE(stored.settings, record.settings);
    m_view->applyRecord(stored);
    QCOMPARE(m_view->syncSettings(), sync);
    QCOMPARE(m_view->sessionRecord().settings, stored.settings);
}

QTEST_MAIN(TestFolderSyncView)
#include "test_folder_sync_view.moc"
