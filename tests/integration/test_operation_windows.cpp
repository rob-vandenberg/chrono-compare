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

#include "operations/attributes_dialog.h"
#include "operations/delete_dialog.h"
#include "operations/folder_target_dialog.h"
#include "operations/operation_builders.h"
#include "operations/operation_question_dialogs.h"
#include "operations/operation_runner.h"
#include "operations/rename_dialog.h"
#include "operations/side_operation_dialog.h"
#include "operations/touch_dialog.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_operation_windows.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: The warning about links when folders on an FTP server are deleted
// v0.0.7: Initial release

using namespace chrono_compare::operations;
using chrono_compare::folders::Side;

namespace {

template <typename Button = QAbstractButton>
Button* buttonWith(const QWidget* window, const QString& text)
{
    for (Button* button : window->findChildren<Button*>()) {
        if (button->text().remove(QLatin1Char('&')).startsWith(text))
            return button;
    }
    return nullptr;
}

bool mayAccept(const QDialog& dialog)
{
    return dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled();
}

bool warnsOfFtpLinks(const QDialog& dialog)
{
    const auto* warning = dialog.findChild<QLabel*>(QStringLiteral("ftpLinksWarning"));
    return warning && !warning->isHidden()
        && warning->text()
        == QStringLiteral(
            "Some FTP servers show links as folders. Deleting such a folder also deletes the files it leads to.");
}

} // namespace

class TestOperationWindows : public QObject
{
    Q_OBJECT

private slots:
    void copy_to_side_waits_for_the_direction();
    void delete_asks_for_a_side_when_told_to();
    void deleting_a_folder_over_ftp_warns_of_links();
    void deleting_a_local_folder_or_a_file_over_ftp_does_not_warn();
    void rename_shows_the_overlap_and_refuses_bad_names();
    void mixed_permissions_stay_as_they_are();
    void touch_gives_the_chosen_time();
    void a_relative_target_folder_is_below_the_base_folder();
    void a_question_is_answered_in_its_window();
    void closing_the_view_ends_its_operation();

private:
    void write(const QString& path, qint64 seconds);
    OperationRequest copyOfNewer();

    std::unique_ptr<QTemporaryDir> m_folder;
};

void TestOperationWindows::write(const QString& path, qint64 seconds)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(path.toUtf8());
    file.flush();
    file.setFileTime(QDateTime::fromSecsSinceEpoch(seconds), QFileDevice::FileModificationTime);
}

OperationRequest TestOperationWindows::copyOfNewer()
{
    m_folder = std::make_unique<QTemporaryDir>();
    write(m_folder->filePath("left"), 1'000'000'000);
    write(m_folder->filePath("right"), 1'000'000'100);
    OperationRequest request;
    request.title = QStringLiteral("Copy to Right");
    request.actions = actionsToSide(ActionKind::Copy,
                                    {{m_folder->filePath("left"), m_folder->filePath("right"), "x"}}, Side::Left);
    return request;
}

void TestOperationWindows::copy_to_side_waits_for_the_direction()
{
    SideOperationDialog::Setup setup;
    setup.selection = {3, 1, {}};
    SideOperationDialog dialog(setup);
    QVERIFY(!mayAccept(dialog));
    buttonWith<QRadioButton>(&dialog, "Left")->click();
    QVERIFY(mayAccept(dialog));
    QCOMPARE(dialog.targetSide(), Side::Left);
}

void TestOperationWindows::delete_asks_for_a_side_when_told_to()
{
    DeleteDialog::Setup setup;
    setup.leftItems = setup.rightItems = 2;
    setup.requireSide = true;
    DeleteDialog dialog(setup);
    QVERIFY(!mayAccept(dialog));
    buttonWith<QCheckBox>(&dialog, "Right")->click();
    QVERIFY(mayAccept(dialog) && dialog.right() && !dialog.left() && dialog.useTrash());
}

void TestOperationWindows::deleting_a_folder_over_ftp_warns_of_links()
{
    DeleteDialog::Setup setup;
    setup.selection = {0, 1, QStringLiteral("site")};
    setup.rightItems = setup.rightFolders = 1;
    setup.leftFolder = QStringLiteral("/home/me/site");
    setup.rightFolder = QStringLiteral("ftp://me@example.org/www");
    DeleteDialog dialog(setup);
    QVERIFY(warnsOfFtpLinks(dialog));
    buttonWith<QCheckBox>(&dialog, "Right")->click(); // the folder over FTP is no longer deleted
    QVERIFY(!warnsOfFtpLinks(dialog));
}

void TestOperationWindows::deleting_a_local_folder_or_a_file_over_ftp_does_not_warn()
{
    DeleteDialog::Setup setup;
    setup.selection = {1, 1, {}};
    setup.leftItems = setup.leftFolders = 1;
    setup.rightItems = 1;
    setup.leftFolder = QStringLiteral("/home/me/site");
    setup.rightFolder = QStringLiteral("ftp://me@example.org/www");
    DeleteDialog dialog(setup);
    QVERIFY(dialog.left() && dialog.right());
    QVERIFY(!warnsOfFtpLinks(dialog));
}

void TestOperationWindows::rename_shows_the_overlap_and_refuses_bad_names()
{
    RenameDialog dialog({"abc1.txt", "abc2.txt"});
    auto* mask = dialog.findChild<QLineEdit*>("newMask");
    QCOMPARE(mask->text(), QStringLiteral("abc?.txt"));
    QVERIFY(!mayAccept(dialog));
    mask->setText("xyz?.txt");
    QVERIFY(mayAccept(dialog));
    QCOMPARE(dialog.newNames(), (QStringList{"xyz1.txt", "xyz2.txt"}));
    mask->setText("a/b?.txt");
    QVERIFY(!mayAccept(dialog));
    buttonWith<QRadioButton>(&dialog, "Regular")->click();
    dialog.findChild<QLineEdit*>("oldMask")->setText("abc(");
    QVERIFY(!mayAccept(dialog));
    dialog.findChild<QLineEdit*>("oldMask")->setText("abc(\\d)");
    mask->setText("$1");
    QCOMPARE(dialog.newNames(), (QStringList{"1.txt", "2.txt"}));
}

void TestOperationWindows::mixed_permissions_stay_as_they_are()
{
    AttributesDialog dialog({2, 0, {}}, {0644, 0600});
    QCOMPARE(dialog.permissionsToSet(), quint32(0600));
    QCOMPARE(dialog.permissionsToClear(), quint32(0133));
}

void TestOperationWindows::touch_gives_the_chosen_time()
{
    TouchDialog::Setup setup;
    setup.startWithLastTouch = true;
    setup.lastTouch = QDateTime::fromSecsSinceEpoch(1'000'000'000);
    TouchDialog dialog(setup);
    QCOMPARE(dialog.time(), std::optional(setup.lastTouch));
    buttonWith<QRadioButton>(&dialog, "Copy")->click();
    QVERIFY(!dialog.time());
}

void TestOperationWindows::a_relative_target_folder_is_below_the_base_folder()
{
    FolderTargetDialog::Setup setup;
    setup.baseFolder = QStringLiteral("/base");
    setup.recentFolders = {QStringLiteral("../out/")};
    FolderTargetDialog dialog(setup);
    QCOMPARE(dialog.folder(), QStringLiteral("/out"));
    QCOMPARE(dialog.structure(), FolderStructure::KeepRelative);
}

void TestOperationWindows::a_question_is_answered_in_its_window()
{
    const OperationRequest request = copyOfNewer();
    QWidget window;
    window.show();
    OperationRunner runner(&window);
    QSignalSpy finished(&runner, &OperationRunner::finished);
    runner.run(request);
    QTRY_VERIFY(window.findChild<OperationQuestionDialog*>());
    buttonWith<QPushButton>(window.findChild<OperationQuestionDialog*>(), "Yes")->click();
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(finished.first().first().value<OperationResult>().done, 1);
    QCOMPARE(QFileInfo(m_folder->filePath("right")).lastModified().toSecsSinceEpoch(), 1'000'000'000);
    QVERIFY(!runner.isRunning());
}

void TestOperationWindows::closing_the_view_ends_its_operation()
{
    const OperationRequest request = copyOfNewer();
    auto window = std::make_unique<QWidget>();
    window->show();
    auto* runner = new OperationRunner(window.get());
    runner->run(request);
    QTRY_VERIFY(window->findChild<OperationQuestionDialog*>());
    window.reset();
    QCOMPARE(QFileInfo(m_folder->filePath("right")).lastModified().toSecsSinceEpoch(), 1'000'000'100);
}

QTEST_MAIN(TestOperationWindows)
#include "test_operation_windows.moc"
