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
#include "folders/folder_contents.h"
#include "folders/folder_file_operations.h"
#include "frame/file_operation_options.h"
#include "folders/folder_compare_view.h"
#include "folders/folder_log_panel.h"
#include "folders/folder_session_record.h"
#include "folders/folder_settings_tabs.h"
#include "folders/quick_compare_dialog.h"
#include "folders/local_folder_source.h"
#include "frame/command_bars.h"
#include "frame/main_window.h"
#include "frame/session_store.h"
#include "frame/window_manager.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QSettings>
#include <QLineEdit>
#include <QMimeData>
#include <QTemporaryDir>
#include <QToolBar>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_folder_compare_view.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Reading that was stopped
// v0.0.13: Follows the selection
// v0.0.10: Initial release

using namespace chrono_compare;
using namespace chrono_compare::folders;
namespace ids = folder_command_ids;

namespace {

// What the file operations are asked to do.
class RecordingOperations : public FileOperationRequests
{
public:
    explicit RecordingOperations(QList<FileOperationRequest>& requests)
        : m_requests(requests)
    {
    }

    bool isAvailable(const FileOperationRequest& request) const override
    {
        return request.selection.left + request.selection.right > 0;
    }
    void runMerge(const FileOperationRequest&, const QString&, const QList<operations::Action>&,
                  const std::shared_ptr<const void>&) override
    {
    }
    bool isRunning(const QWidget*) const override { return false; }
    void cancel(const QWidget*) override {}
    void runSynchronization(const FileOperationRequest&, const QString&, const QList<operations::Action>&,
                            bool) override
    {
    }
    void run(const FileOperationRequest& request) override { m_requests.append(request); }

private:
    QList<FileOperationRequest>& m_requests;
};

} // namespace

class TestFolderCompareView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void the_trees_show_the_two_folders_side_by_side();
    void differences_hide_what_is_the_same_and_folders_open();
    void a_key_moves_and_a_click_selects_one_side();
    void next_difference_opens_the_folder_it_is_in();
    void the_filter_box_hides_files_and_peek_shows_them_again();
    void base_folders_change_and_go_back();
    void a_folder_that_does_not_exist_says_so();
    void a_dropped_folder_becomes_the_base_of_its_side();
    void file_operations_get_the_selection_and_are_disabled_without();
    void a_copy_to_the_other_side_is_done_and_shown();
    void a_folder_is_copied_without_what_the_filters_hide();
    void a_mirror_asks_first_and_makes_the_sides_equal();
    void an_operation_does_nothing_when_reading_was_stopped();
    void dragged_files_are_copied_to_the_other_side();
    void the_next_files_with_differences_take_the_place_of_a_child();
    void a_text_session_tells_its_result();
    void a_side_without_editing_is_never_changed();
    void the_session_is_kept_with_its_settings();
    void the_settings_tabs_keep_every_setting();
    void quick_compare_says_that_files_differ();
    void an_ignored_difference_is_shown_as_the_same();

private:
    void write(const QString& path, const QByteArray& text, int minutes = 0);
    QString path(const QString& name) const { return m_folder->filePath(name); }
    int rowOf(const QString& name);
    QStringList names();
    void run(const QString& id, bool checked = true) { QVERIFY(m_view->runCommand(id, checked)); }
    bool isEnabled(const QString& id) const { return m_view->commandState(id)->enabled; }

    void useRealOperations();

    QString m_question;
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    FolderCompareView* m_view = nullptr;
};

void TestFolderCompareView::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
    FileOperationRequests::setInstance(nullptr);
}

void TestFolderCompareView::write(const QString& name, const QByteArray& text, int minutes)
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

void TestFolderCompareView::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    write(QStringLiteral("left/sub/inner.txt"), "new text", 5);
    write(QStringLiteral("right/sub/inner.txt"), "old");
    write(QStringLiteral("left/differ.txt"), "one");
    write(QStringLiteral("right/differ.txt"), "three", 1);
    write(QStringLiteral("left/same.txt"), "same");
    write(QStringLiteral("right/same.txt"), "same");
    write(QStringLiteral("left/only-left.log"), "left");
    write(QStringLiteral("right/only-right.txt"), "right");
    m_manager = std::make_unique<WindowManager>(path(QStringLiteral("settings.ini")));
    MainWindow* window = m_manager->openWindow();
    window->resize(1260, 655);
    SessionRecord record;
    record.paths = {path(QStringLiteral("left")), path(QStringLiteral("right"))};
    m_view = dynamic_cast<FolderCompareView*>(
        m_manager->openSession(record, SessionOrigin::Home, window->currentView()));
    QVERIFY(m_view != nullptr);
    QTRY_VERIFY(m_view->comparison().root()->scanState == ScanState::Scanned && !m_view->comparison().isScanning());
    QTRY_VERIFY(m_view->selection().currentRow() == 0);
}

void TestFolderCompareView::cleanup()
{
    FileOperationRequests::setInstance(nullptr);
    m_manager.reset();
}

QStringList TestFolderCompareView::names()
{
    QStringList result;
    for (const FolderRow& row : m_view->model().rows()) {
        result.append(row.node->anyEntry().name);
    }
    return result;
}

int TestFolderCompareView::rowOf(const QString& name)
{
    return static_cast<int>(names().indexOf(name));
}

void TestFolderCompareView::the_trees_show_the_two_folders_side_by_side()
{
    QCOMPARE(names(), (QStringList{QStringLiteral("sub"), QStringLiteral("differ.txt"),
                                   QStringLiteral("only-left.log"), QStringLiteral("only-right.txt"),
                                   QStringLiteral("same.txt")}));
    const FolderNode* orphan = m_view->model().row(2).node;
    QVERIFY(orphan->has(Side::Left) && !orphan->has(Side::Right));
    QVERIFY(m_view->selection().sidesOf(m_view->model().row(0)).both());
    QTRY_COMPARE(m_view->statusTexts().first().text, QStringLiteral("3 file(s), 11 bytes"));
    QVERIFY(m_view->logPanel().lines().last().contains(QStringLiteral("Load comparison: ")));
    QCOMPARE(m_view->title(), QStringLiteral("left <--> right"));
}

void TestFolderCompareView::differences_hide_what_is_the_same_and_folders_open()
{
    run(ids::differences);
    QVERIFY(!names().contains(QStringLiteral("same.txt")));
    QVERIFY(m_view->commandState(ids::differences)->checked);
    run(ids::expandAll);
    QCOMPARE(rowOf(QStringLiteral("inner.txt")), 1);
    run(ids::collapseAll);
    QCOMPARE(rowOf(QStringLiteral("inner.txt")), -1);
    run(ids::selectOrphansLeft);
    QCOMPARE(m_view->selection().rows().size(), 1);
    run(ids::copyFilename);
    QCOMPARE(QApplication::clipboard()->text(), path(QStringLiteral("left/only-left.log")));
}

void TestFolderCompareView::a_key_moves_and_a_click_selects_one_side()
{
    FolderTreeView& tree = m_view->display().tree();
    QTest::keyClick(&tree, Qt::Key_Down);
    QCOMPARE(m_view->selection().currentRow(), 1);
    QTest::keyClick(&tree, Qt::Key_Left);
    QCOMPARE(m_view->selection().rows().first().sides, (SideMark{true, false}));
    QTest::keyClick(&tree, Qt::Key_Down, Qt::ShiftModifier);
    QCOMPARE(m_view->selection().rows().size(), 2);
    QTest::mouseClick(tree.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(tree.width() - 100, 5));
    QCOMPARE(m_view->selection().rows().size(), 1);
    QCOMPARE(m_view->selection().rows().first().sides, (SideMark{false, true}));
    // Enter opens the folder.
    QTest::keyClick(&tree, Qt::Key_Return);
    QCOMPARE(rowOf(QStringLiteral("inner.txt")), 1);
}

void TestFolderCompareView::next_difference_opens_the_folder_it_is_in()
{
    run(ids::nextDifference);
    QCOMPARE(m_view->selection().currentNode()->anyEntry().name, QStringLiteral("inner.txt"));
    run(ids::nextDifference);
    QCOMPARE(m_view->selection().currentNode()->anyEntry().name, QStringLiteral("differ.txt"));
    run(ids::previousDifference);
    QCOMPARE(m_view->selection().currentNode()->anyEntry().name, QStringLiteral("inner.txt"));
}

void TestFolderCompareView::the_filter_box_hides_files_and_peek_shows_them_again()
{
    auto* edit = m_view->window()->findChild<QToolBar*>()->findChild<QComboBox*>();
    QVERIFY(edit != nullptr);
    QCOMPARE(edit->currentText(), QStringLiteral("*.*"));
    edit->setEditText(QStringLiteral("-*.log"));
    QTest::keyClick(edit->lineEdit(), Qt::Key_Return);
    QTRY_VERIFY(!names().contains(QStringLiteral("only-left.log")));
    run(ids::suppressFilters, true);
    QTRY_VERIFY(names().contains(QStringLiteral("only-left.log")));
}

void TestFolderCompareView::base_folders_change_and_go_back()
{
    run(ids::swap);
    QCOMPARE(m_view->baseFolders().left, path(QStringLiteral("right")));
    run(ids::upBoth);
    QCOMPARE(m_view->baseFolders().left, m_folder->path());
    run(ids::back);
    run(ids::back);
    QCOMPARE(m_view->baseFolders().left, path(QStringLiteral("left")));
    QVERIFY(!isEnabled(ids::back));
    QVERIFY(isEnabled(ids::forward));
}

void TestFolderCompareView::a_folder_that_does_not_exist_says_so()
{
    m_view->setBaseFolders({path(QStringLiteral("left")), path(QStringLiteral("nothing"))});
    QTRY_COMPARE(m_view->comparison().root()->scanState, ScanState::Failed);
    QCOMPARE(m_view->model().count(), 0);
    QVERIFY(!m_view->comparison().root()->errors[index(Side::Right)].isEmpty());
    m_view->grab();
}

void TestFolderCompareView::a_dropped_folder_becomes_the_base_of_its_side()
{
    FolderDisplay& display = m_view->display();
    QMimeData data;
    data.setUrls({QUrl::fromLocalFile(path(QStringLiteral("left/sub")))});
    const QPointF place(display.width() - 50, 200);
    QDragEnterEvent enter(place.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&display, &enter);
    QDropEvent drop(place, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&display, &drop);
    QTRY_COMPARE(m_view->baseFolders().right, path(QStringLiteral("left/sub")));
    QCOMPARE(m_view->baseFolders().left, path(QStringLiteral("left")));
}

void TestFolderCompareView::file_operations_get_the_selection_and_are_disabled_without()
{
    QVERIFY(!isEnabled(ids::copyToRight));
    QVERIFY(!isEnabled(ids::deleteItems));
    QList<FileOperationRequest> requests;
    FileOperationRequests::setInstance(std::make_unique<RecordingOperations>(requests));
    m_view->selection().select(rowOf(QStringLiteral("only-left.log")), {true, false});
    run(ids::copyToOtherSide);
    QCOMPARE(requests.size(), 1);
    QCOMPARE(requests.first().operation, FileOperation::CopyToRight);
    QCOMPARE(requests.first().items.size(), 1);
    QCOMPARE(requests.first().items.first().paths[index(Side::Left)], QByteArray("only-left.log"));
    QVERIFY(requests.first().items.first().selected[index(Side::Left)]);
    QCOMPARE(requests.first().baseFolders[index(Side::Right)], path(QStringLiteral("right")));
}

void TestFolderCompareView::useRealOperations()
{
    FileOperationRequests::setInstance(std::make_unique<FolderFileOperations>());
    FileOperationOptions options;
    options.confirmCopy = false;
    options.confirmOverwritingNewer = false;
    options.save(m_manager->settings());
}

void TestFolderCompareView::a_copy_to_the_other_side_is_done_and_shown()
{
    useRealOperations();
    m_view->selection().select(rowOf(QStringLiteral("only-left.log")), {true, false});
    run(ids::copyToRight);
    QTRY_COMPARE(m_view->model().row(rowOf(QStringLiteral("only-left.log"))).node->status[0], ItemStatus::Same);
    QVERIFY(QFile::exists(path(QStringLiteral("right/only-left.log"))));
    // The line is still the selected one.
    QCOMPARE(m_view->selection().rows().size(), 1);
    QVERIFY(m_view->logPanel().lines().last().contains(QStringLiteral("Copy to Right")));
}

void TestFolderCompareView::a_folder_is_copied_without_what_the_filters_hide()
{
    useRealOperations();
    write(QStringLiteral("left/new/kept.txt"), "kept");
    write(QStringLiteral("left/new/hidden.log"), "hidden");
    FolderSettings settings = m_view->settings();
    settings.nameFilter.excludeFiles = {QStringLiteral("*.log")};
    m_view->applySettings(settings);
    QTRY_VERIFY(rowOf(QStringLiteral("new")) >= 0);
    m_view->selection().select(rowOf(QStringLiteral("new")), {true, false});
    run(ids::copyToRight);
    QTRY_VERIFY(QFile::exists(path(QStringLiteral("right/new/kept.txt"))));
    QTRY_VERIFY(!FileOperationRequests::instance()->isRunning(m_view));
    QVERIFY(!QFile::exists(path(QStringLiteral("right/new/hidden.log"))));
}

void TestFolderCompareView::a_mirror_asks_first_and_makes_the_sides_equal()
{
    useRealOperations();
    run(ids::selectAll);
    QTimer::singleShot(0, this, [this] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (dialog != nullptr) {
            m_question = dialog->findChild<QLabel*>()->text();
            dialog->accept();
        }
    });
    m_manager->settings().setValue(QStringLiteral("file-operations/use-trash"), false);
    run(ids::mirrorToRight);
    QVERIFY(m_question.contains(QStringLiteral("Copy 3 file(s) to right")));
    QVERIFY(m_question.contains(QStringLiteral("Delete 1 file(s) on right")));
    QTRY_VERIFY(!QFile::exists(path(QStringLiteral("right/only-right.txt"))));
    QTRY_VERIFY(!FileOperationRequests::instance()->isRunning(m_view));
    QVERIFY(QFile::exists(path(QStringLiteral("right/only-left.log"))));
    run(ids::differences);
    QTRY_COMPARE(names(), QStringList());
}

void TestFolderCompareView::an_operation_does_nothing_when_reading_was_stopped()
{
    useRealOperations();
    m_view->comparison().stop();
    const QSet<FolderRowKey> keys{m_view->model().row(0).key};
    // As if Stop was pressed before the folder was read.
    FolderSettings settings = m_view->settings();
    settings.handling.scanInBackground = false;
    m_view->applySettings(settings);
    run(ids::fullRefresh);
    QTRY_VERIFY(m_view->comparison().root()->scanState == ScanState::Scanned && !m_view->comparison().isScanning());
    const auto stopping = connect(&m_view->comparison(), &FolderComparison::nodeChanged, this,
                                  [this] { m_view->comparison().stop(); });
    QCOMPARE(readFoldersWhole(&m_view->comparison(), keys, m_view), FoldersRead::Stopped);
    disconnect(stopping);
    QCOMPARE(readFoldersWhole(&m_view->comparison(), keys, m_view), FoldersRead::Whole);
}

void TestFolderCompareView::dragged_files_are_copied_to_the_other_side()
{
    QList<FileOperationRequest> requests;
    FileOperationRequests::setInstance(std::make_unique<RecordingOperations>(requests));
    FolderDisplay& display = m_view->display();
    m_view->selection().select(rowOf(QStringLiteral("only-left.log")), {true, false});
    emit display.itemsDropped(Side::Right, false);
    QTRY_COMPARE(requests.size(), 1);
    QCOMPARE(requests.first().operation, FileOperation::CopyToRight);
}

void TestFolderCompareView::the_next_files_with_differences_take_the_place_of_a_child()
{
    run(ids::expandAll);
    SessionRecord record;
    record.type = SessionType::TextCompare;
    record.paths = {path(QStringLiteral("left/sub/inner.txt")), path(QStringLiteral("right/sub/inner.txt"))};
    SessionView* child = m_manager->openSession(record, SessionOrigin::Child, m_view);
    QVERIFY(m_view->hasDifferenceFiles(*child, true, false));
    QVERIFY(!m_view->hasDifferenceFiles(*child, true, true));
    QVERIFY(!m_view->hasDifferenceFiles(*child, false, false));
    const QPointer<SessionView> first(child);
    m_view->openDifferenceFiles(*child, true, false);
    QTRY_VERIFY(!first);
    SessionView* next = m_manager->windowOf(m_view)->currentView();
    QCOMPARE(next->sessionRecord().paths.value(0), path(QStringLiteral("left/differ.txt")));
    QCOMPARE(next->parentView(), m_view);
}

void TestFolderCompareView::a_text_session_tells_its_result()
{
    // The same but for the time: only the contents tell.
    write(QStringLiteral("left/touched.txt"), "same text", 9);
    write(QStringLiteral("right/touched.txt"), "same text");
    run(ids::refresh);
    QTRY_VERIFY(rowOf(QStringLiteral("touched.txt")) >= 0);
    emit m_view->display().tree().activated(m_view->model().row(rowOf(QStringLiteral("touched.txt"))).node, {true, true});
    QTRY_COMPARE(m_view->model().row(rowOf(QStringLiteral("touched.txt"))).node->status[0], ItemStatus::Same);
}

void TestFolderCompareView::a_side_without_editing_is_never_changed()
{
    useRealOperations();
    FolderSettings settings = m_view->settings();
    settings.sides[index(Side::Right)].disableEditing = true;
    m_view->applySettings(settings);
    run(ids::selectAll);
    QTRY_VERIFY(isEnabled(ids::copyToLeft));
    QVERIFY(!isEnabled(ids::copyToRight));
    QVERIFY(!isEnabled(ids::mirrorToRight));
    QVERIFY(!isEnabled(ids::moveToLeft));
    SessionRecord child;
    child.type = SessionType::TextCompare;
    QVERIFY(m_view->childRecord(child).settings.value(QStringLiteral("right")).toMap().value(
        QStringLiteral("disable-editing")).toBool());
}

void TestFolderCompareView::the_session_is_kept_with_its_settings()
{
    FolderSettings settings = m_view->settings();
    settings.comparison.compareNameCase = true;
    settings.description = QStringLiteral("Backup");
    m_view->applySettings(settings);
    const SessionRecord record = m_view->sessionRecord();
    QCOMPARE(record.paths.size(), 2);
    auto* second = dynamic_cast<FolderCompareView*>(m_manager->openSession(record, SessionOrigin::New, m_view));
    QVERIFY(second != nullptr);
    QCOMPARE(second->settings(), m_view->settings());
}

void TestFolderCompareView::the_settings_tabs_keep_every_setting()
{
    FolderSettings settings;
    settings.sides[index(Side::Left)] = {QStringLiteral("/a"), true};
    settings.description = QStringLiteral("Text");
    settings.comparison.compareContents = true;
    settings.comparison.contentMethod = ContentMethod::Crc;
    settings.comparison.compareOwner = true;
    settings.comparison.timestampToleranceSeconds = 7;
    settings.handling.expandWhenLoading = true;
    settings.handling.archives = ArchiveHandling::AsFiles;
    settings.handling.refreshInterval = 3;
    settings.handling.refreshUnit = RefreshUnit::Hours;
    settings.nameFilter.excludeFiles = {QStringLiteral("*.o"), QStringLiteral("*.a")};
    OtherFilter large;
    large.kind = OtherFilter::Kind::LargerThan;
    large.bytes = 4096;
    settings.otherFilters = {large};
    settings.alignmentOverrides = {{QStringLiteral("*.gif"), QStringLiteral("*.png"), false, {}}};
    settings.formatOverrides = {{QStringLiteral("html"), false}};
    SessionRecord record;
    storeFolderSettings(settings, record);
    SessionRecord stored;
    const std::unique_ptr<SessionSettingsTabs> tabs(createFolderSettingsTabs());
    tabs->showSpecs();
    tabs->load(record);
    tabs->store(stored);
    QCOMPARE(folderSettingsOf(stored), settings);
    // Taken over by the view, as the Session Settings dialog does.
    m_view->applyRecord(stored);
    QCOMPARE(m_view->settings().description, QStringLiteral("Text"));
}

void TestFolderCompareView::quick_compare_says_that_files_differ()
{
    const FolderNode* node = m_view->model().row(rowOf(QStringLiteral("differ.txt"))).node;
    const ContentFile left{std::make_shared<LocalFolderSource>(path(QStringLiteral("left"))), "differ.txt",
                           *node->entry(Side::Left)};
    const ContentFile right{std::make_shared<LocalFolderSource>(path(QStringLiteral("right"))), "differ.txt",
                            *node->entry(Side::Right)};
    QuickCompareDialog dialog(left, QStringLiteral("left"), right, QStringLiteral("right"), ContentMethod::Binary,
                              nullptr);
    QTRY_COMPARE(dialog.resultText(), QStringLiteral("The files are different."));
}

void TestFolderCompareView::an_ignored_difference_is_shown_as_the_same()
{
    m_view->selection().select(rowOf(QStringLiteral("differ.txt")), {true, true});
    run(ids::ignored, true);
    run(ids::differences);
    QTRY_VERIFY(!names().contains(QStringLiteral("differ.txt")));
}

QTEST_MAIN(TestFolderCompareView)
#include "test_folder_compare_view.moc"
