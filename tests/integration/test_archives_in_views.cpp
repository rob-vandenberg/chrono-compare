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


#include "../own_folders.h"
#include "../archive_files.h"
#include "folders/folder_command_ids.h"
#include "folders/folder_compare_view.h"
#include "folders/folder_file_operations.h"
#include "frame/window_manager.h"
#include "frame/file_operation_options.h"
#include "places/archive_types.h"
#include "places/open_externally.h"
#include "places/password_dialog.h"
#include "places/place_services.h"
#include "places/places.h"
#include "places/snapshot_dialog.h"
#include "places/snapshot_progress.h"
#include "frame/main_window.h"
#include "sessions/program.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QDir>
#include <QTest>
#include <QtConcurrentRun>

#include <atomic>

// --- Version ------------------------------------------------------------
// test_archives_in_views.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

using namespace chrono_compare;

class TestArchivesInViews : public QObject
{
    Q_OBJECT

    const OwnFolders m_ownFolders{};

private slots:
    void cleanup()
    {
        places::closeAll();
        places::ArchiveTypes::setCurrent(places::ArchiveTypes());
    }

    void the_masks_are_stored();
    void a_password_is_asked_and_its_question_can_be_cancelled();
    void a_snapshot_is_asked_for();
    void an_archive_is_opened_and_a_file_of_it_copied();
    void a_file_that_cannot_be_opened_is_told();
};

void TestArchivesInViews::the_masks_are_stored()
{
    const QTemporaryDir folder;
    QSettings settings(folder.filePath("settings.ini"), QSettings::IniFormat);
    QVERIFY(places::isArchiveName("a.ZIP"));
    QVERIFY(!places::isArchiveName("a.cbz"));
    places::ArchiveTypes::setCurrent(
        places::ArchiveTypes::withMasks({{"zip", "*.cbz"}, {"7z", QString()}}));
    PlaceServices::saveArchiveTypes(settings);
    places::ArchiveTypes::setCurrent(places::ArchiveTypes());
    PlaceServices::loadArchiveTypes(settings);
    QVERIFY(places::isArchiveName("a.cbz"));
    QVERIFY(!places::isArchiveName("a.zip"));
    QVERIFY(!places::isArchiveName("a.7z"));
    QCOMPARE(places::ArchiveTypes::current()->typeOf("x.tar.gz")->id, QStringLiteral("tar-gzip"));
}

void TestArchivesInViews::a_password_is_asked_and_its_question_can_be_cancelled()
{
    const QTemporaryDir folder;
    const QString zip = folder.filePath("p.zip");
    QVERIFY(writeArchive(zip, {{"a.txt", "secret"}}, ARCHIVE_FORMAT_ZIP, 0, "sesame"));
    Program program(folder.filePath("settings"), folder.filePath("settings.ini"));
    const auto fetch = [zip](const places::StopRequested& stop) {
        return QtConcurrent::run([zip, stop] {
            const FileResult<places::LocalCopy> copy = places::fetch(*places::find(zip + "/a.txt"), stop);
            QFile file(copy.ok() ? copy.value->path : QString());
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("error");
        });
    };
    const auto question = [] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<PasswordDialog*>(widget); dialog != nullptr && dialog->isVisible()) {
                return dialog;
            }
        }
        return static_cast<PasswordDialog*>(nullptr);
    };
    // The job is cancelled: the question goes.
    std::atomic<bool> isCancelled = false;
    QFuture<QByteArray> cancelled = fetch([&isCancelled] { return isCancelled.load(); });
    QTRY_VERIFY(question() != nullptr);
    isCancelled = true;
    QTRY_VERIFY(cancelled.isFinished());
    QTRY_VERIFY(question() == nullptr);

    QFuture<QByteArray> read = fetch({});
    QTRY_VERIFY(question() != nullptr);
    question()->findChild<QLineEdit*>("password")->setText("sesame");
    question()->accept();
    QTRY_VERIFY(read.isFinished());
    QCOMPARE(read.result(), QByteArray("secret"));
    QTRY_VERIFY(question() == nullptr);
}

void TestArchivesInViews::a_snapshot_is_asked_for()
{
    const QTemporaryDir folder;
    QVERIFY(QDir(folder.path()).mkpath("data"));
    QSettings settings(folder.filePath("settings.ini"), QSettings::IniFormat);
    SnapshotDialog::Setup setup;
    setup.session.emplace();
    setup.rightFolder = folder.filePath("data");
    SnapshotDialog dialog(setup, settings, nullptr);
    QPushButton* ok = dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
    QVERIFY(ok->isEnabled());
    SnapshotRequest request = dialog.request();
    QCOMPARE(request.folder, folder.filePath("data"));
    QVERIFY(request.filters.has_value());
    request.target = folder.filePath("s.ccss");
    SnapshotProgress progress(request, nullptr);
    progress.start();
    QTRY_VERIFY(!progress.isVisible());
    QVERIFY(QFile::exists(request.target));
}

void TestArchivesInViews::an_archive_is_opened_and_a_file_of_it_copied()
{
    const QTemporaryDir folder;
    const QDir dir(folder.path());
    QVERIFY(dir.mkpath("left") && dir.mkpath("right"));
    QVERIFY(writeArchive(dir.filePath("left/a.zip"), {{"new.txt", "new"}, {"same", "s"}}, ARCHIVE_FORMAT_ZIP));
    QVERIFY(writeArchive(dir.filePath("right/a.zip"), {{"same", "s"}}, ARCHIVE_FORMAT_ZIP));
    WindowManager manager(dir.filePath("settings.ini"));
    FileOperationRequests::setInstance(std::make_unique<FolderFileOperations>());
    FileOperationOptions options;
    options.confirmCopy = false;
    options.save(manager.settings());
    MainWindow* window = manager.openWindow();
    SessionRecord record;
    record.paths = {dir.filePath("left"), dir.filePath("right")};
    auto* view = dynamic_cast<FolderCompareView*>(
        manager.openSession(record, SessionOrigin::Home, window->currentView()));
    QVERIFY(view != nullptr);
    QTRY_COMPARE(view->model().count(), 1);
    QVERIFY(!window->grab().isNull()); // the closed archive has its icon
    view->selection().select(0, {true, true});
    QVERIFY(view->runCommand(folder_command_ids::open, false));
    QTRY_COMPARE(view->model().count(), 3);
    QVERIFY(!window->grab().isNull());
    QCOMPARE(view->model().row(1).node->anyEntry().name, QStringLiteral("new.txt"));
    view->selection().select(1, {true, false});
    QVERIFY(view->runCommand(folder_command_ids::copyToRight, false));
    QTRY_VERIFY(!FileOperationRequests::instance()->isRunning(view));
    QCOMPARE(archiveNames(dir.filePath("right/a.zip")), (QByteArrayList{"same", "new.txt"}));
    QTRY_COMPARE(view->model().row(1).node->status[0], folders::ItemStatus::Same);
    FileOperationRequests::setInstance(nullptr);
}

void TestArchivesInViews::a_file_that_cannot_be_opened_is_told()
{
    const QTemporaryDir folder;
    const QString zip = folder.filePath("a.zip");
    QVERIFY(writeArchive(zip, {{"a.txt", "a"}}, ARCHIVE_FORMAT_ZIP));
    QWidget window;
    window.show();
    openWithApplication(zip + "/gone.txt", &window);
    QMessageBox* message = nullptr;
    QTRY_VERIFY((message = window.findChild<QMessageBox*>()) != nullptr && message->isVisible());
    QVERIFY(message->text().contains(QLatin1String("gone.txt")));
    message->accept();
}

QTEST_MAIN(TestArchivesInViews)
#include "test_archives_in_views.moc"
