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
#include "folders/folder_log_panel.h"
#include "foldermerge/folder_merge_view.h"
#include "foldermerge/merge_command_ids.h"
#include "foldermerge/merge_session_record.h"
#include "foldermerge/merge_settings_tabs.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "textmerge/text_merge_view.h"

#include <QApplication>
#include <QDialog>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_folder_merge_view.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The way to Text Merge
// v0.0.15: Initial release

using namespace chrono_compare;
using namespace chrono_compare::folders;
using foldermerge::MergeTarget;
namespace ids = folder_command_ids;
namespace own = merge_command_ids;

class TestFolderMergeView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup() { m_manager.reset(); }
    void the_versions_stand_beside_each_other();
    void merging_fills_the_output_and_leaves_conflicts();
    void one_side_is_copied_to_the_output();
    void without_an_output_nothing_can_be_merged();
    void the_session_is_kept();
    void a_conflict_opens_in_a_text_merge_with_each_version_in_its_place();

private:
    void write(const QString& name, const QByteArray& text, int minutes = 0);
    QByteArray read(const QString& name) const;
    QString path(const QString& name) const { return m_folder->filePath(name); }
    QStringList names();
    void accept();

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    FolderMergeView* m_view = nullptr;
};

void TestFolderMergeView::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

void TestFolderMergeView::write(const QString& name, const QByteArray& text, int minutes)
{
    const QFileInfo info(path(name));
    QVERIFY(QDir().mkpath(info.absolutePath()));
    QFile file(info.filePath());
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
    file.flush();
    QVERIFY(file.setFileTime(QDateTime(QDate(2026, 11, 25), QTime(3, 0)).addSecs(60 * minutes),
                             QFileDevice::FileModificationTime));
}

QByteArray TestFolderMergeView::read(const QString& name) const
{
    QFile file(path(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void TestFolderMergeView::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    for (const char* side : {"left/", "center/", "right/"}) {
        write(QLatin1String(side) + QStringLiteral("changed.txt"), "old");
        write(QLatin1String(side) + QStringLiteral("both.txt"), "1\n2\n3\n4\n5\n6\n7\n8\n9\n");
        write(QLatin1String(side) + QStringLiteral("conflict.txt"), "one");
    }
    write(QStringLiteral("right/changed.txt"), "right new", 5);
    write(QStringLiteral("left/both.txt"), "one\n2\n3\n4\n5\n6\n7\n8\n9\n", 5);
    write(QStringLiteral("right/both.txt"), "1\n2\n3\n4\n5\n6\n7\n8\nnine\n", 6);
    write(QStringLiteral("left/conflict.txt"), "left one", 5);
    write(QStringLiteral("right/conflict.txt"), "right 1", 6);
    m_manager = std::make_unique<WindowManager>(path(QStringLiteral("settings.ini")));
    MainWindow* window = m_manager->openWindow();
    window->resize(1260, 655);
    SessionRecord record;
    record.type = SessionType::FolderMerge;
    record.paths = {path(QStringLiteral("left")), path(QStringLiteral("right")), path(QStringLiteral("center")),
                    path(QStringLiteral("out"))};
    m_view = dynamic_cast<FolderMergeView*>(
        m_manager->openSession(record, SessionOrigin::Home, window->currentView()));
    QVERIFY(m_view != nullptr);
    FolderSettings settings = m_view->settings();
    settings.comparison.compareContents = true;
    m_view->applySettings(settings);
    QTRY_VERIFY(m_view->comparison().root()->scanState == ScanState::Scanned && !m_view->comparison().isScanning()
                && m_view->comparison().comparisonsLeft() == 0 && m_view->selection().currentRow() == 0);
}

QStringList TestFolderMergeView::names()
{
    QStringList result;
    for (const FolderRow& row : m_view->model().rows()) {
        result.append(row.node->anyEntry().name);
    }
    return result;
}

void TestFolderMergeView::accept()
{
    QTimer::singleShot(0, this, [] {
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            dialog->accept();
        }
    });
}

void TestFolderMergeView::the_versions_stand_beside_each_other()
{
    QCOMPARE(names(), (QStringList{QStringLiteral("both.txt"), QStringLiteral("changed.txt"),
                                   QStringLiteral("conflict.txt")}));
    QCOMPARE(m_view->model().row(0).node->status[0], ItemStatus::MergeableChange);
    QCOMPARE(m_view->model().row(1).node->status[0], ItemStatus::RightChange);
    QCOMPARE(m_view->model().row(2).node->status[0], ItemStatus::Conflict);
    FolderTreeView& tree = m_view->display().tree();
    QCOMPARE(tree.panes().size(), 3);
    QTest::mouseClick(tree.viewport(), Qt::LeftButton, Qt::NoModifier,
                      QPoint(tree.paneStart(Side::Center) + 20, 5));
    QCOMPARE(m_view->selection().rows().first().sides, SideMark::only(Side::Center));
    m_view->grab();
    QVERIFY(m_view->runCommand(own::centerPane, false));
    QCOMPARE(tree.panes().size(), 2);
    m_view->grab();
    QVERIFY(m_view->runCommand(own::show.arg(static_cast<int>(MergeDisplayFilter::Conflicts)), true));
    QCOMPARE(names(), QStringList{QStringLiteral("conflict.txt")});
}

void TestFolderMergeView::merging_fills_the_output_and_leaves_conflicts()
{
    m_view->runCommand(ids::selectAll, false);
    QTRY_VERIFY(m_view->commandState(own::merge)->enabled);
    accept();
    QVERIFY(m_view->runCommand(own::merge, false));
    QTRY_COMPARE(read(QStringLiteral("out/both.txt")), QByteArray("one\n2\n3\n4\n5\n6\n7\n8\nnine\n"));
    QTRY_COMPARE(read(QStringLiteral("out/changed.txt")), QByteArray("right new"));
    QVERIFY(!QFile::exists(path(QStringLiteral("out/conflict.txt"))));
    QTRY_VERIFY(!FileOperationRequests::instance()->isRunning(m_view));
    QVERIFY(m_view->logPanel().lines().join(QLatin1Char('\n')).contains(QStringLiteral("left to you: conflict.txt")));
}

void TestFolderMergeView::one_side_is_copied_to_the_output()
{
    m_view->selection().select(static_cast<int>(names().indexOf(QStringLiteral("conflict.txt"))),
                               SideMark::only(Side::Right));
    QTRY_VERIFY(m_view->commandState(own::copyToOutput)->enabled);
    accept();
    QVERIFY(m_view->runCommand(own::copyToOutput, false));
    QTRY_COMPARE(read(QStringLiteral("out/conflict.txt")), QByteArray("right 1"));
}

void TestFolderMergeView::without_an_output_nothing_can_be_merged()
{
    m_view->setTarget(MergeTarget::Other, {});
    m_view->runCommand(ids::selectAll, false);
    QVERIFY(!m_view->commandState(own::merge)->enabled);
    m_view->setTarget(MergeTarget::Left, {});
    QCOMPARE(m_view->outputFolder(), path(QStringLiteral("left")));
}

void TestFolderMergeView::the_session_is_kept()
{
    m_view->setTarget(MergeTarget::Right, path(QStringLiteral("out")));
    const SessionRecord record = m_view->sessionRecord();
    QCOMPARE(record.paths.size(), 4);
    SessionRecord stored = record;
    const std::unique_ptr<SessionSettingsTabs> tabs(createMergeSettingsTabs());
    tabs->showSpecs();
    tabs->load(record);
    tabs->store(stored);
    QCOMPARE(stored.settings, record.settings);
    QCOMPARE(stored.paths, record.paths);
    stored.paths[2].clear();
    m_view->applyRecord(stored);
    QCOMPARE(m_view->baseFolders().center, QString());
    QCOMPARE(m_view->mergeSettings().target, MergeTarget::Right);
    // Swapped, the center and the output stay.
    m_view->runCommand(ids::swap, false);
    QCOMPARE(m_view->baseFolders().left, path(QStringLiteral("right")));
    QCOMPARE(m_view->baseFolders().output, path(QStringLiteral("out")));
}

void TestFolderMergeView::a_conflict_opens_in_a_text_merge_with_each_version_in_its_place()
{
    const qsizetype row = names().indexOf(QStringLiteral("conflict.txt"));
    QVERIFY(row >= 0);
    m_view->selection().select(int(row), SideMark::all());
    m_view->runCommand(ids::open, false);
    TextMergeView* merge = nullptr;
    QTRY_VERIFY((merge = m_view->window()->findChild<TextMergeView*>()) != nullptr);
    QCOMPARE(merge->sessionRecord().paths,
             (QStringList{path(QStringLiteral("left/conflict.txt")), path(QStringLiteral("right/conflict.txt")),
                          path(QStringLiteral("center/conflict.txt")), path(QStringLiteral("out/conflict.txt"))}));
}

QTEST_MAIN(TestFolderMergeView)
#include "test_folder_merge_view.moc"
