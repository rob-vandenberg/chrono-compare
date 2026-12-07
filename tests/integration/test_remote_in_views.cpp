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
#include "folders/folder_compare_view.h"
#include "frame/command_ids.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "places/password_dialog.h"
#include "places/places.h"
#include "remote/credentials.h"
#include "remote/profile_browser.h"
#include "remote/profiles_dialog.h"
#include "remote/remote_places.h"
#include "remote/trust.h"
#include "remote/trust_dialog.h"
#include "sessions/file_session_store.h"
#include "sessions/program.h"

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// test_remote_in_views.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

using namespace chrono_compare;

namespace {

// A service in memory, with a folder and a file.
class SmallPlace : public places::Place
{
public:
    places::PlaceAbilities abilities() const override { return {.isWritable = false, .whyNotWritable = {}}; }
    FileResult<places::PlaceItem> look(const QString& inside, const places::StopRequested&) override
    {
        places::PlaceItem item;
        item.name = inside.mid(inside.lastIndexOf('/') + 1);
        item.type = item.name == "a.txt" ? places::ItemType::File : places::ItemType::Folder;
        item.size = item.isFolder() ? 0 : 5;
        return item.isFolder() && !inside.isEmpty() && inside != "folder"
            ? makeFileError(FileErrorKind::NotFound, inside)
            : FileResult<places::PlaceItem>(item);
    }
    FileResult<std::vector<places::PlaceItem>> list(const QString& inside, const places::StopRequested& stop) override
    {
        if (!inside.isEmpty()) {
            return std::vector<places::PlaceItem>();
        }
        return std::vector<places::PlaceItem>{*look("folder", stop).value, *look("a.txt", stop).value};
    }
    FileResult<places::LocalCopy> fetch(const QString& inside, const places::StopRequested&,
                                        const FileProgress&) override
    {
        return makeFileError(FileErrorKind::NotFound, inside);
    }
    std::unique_ptr<places::PlaceEdit> edit(const places::StopRequested&, FileError*) override { return nullptr; }
};

template <typename Dialog>
Dialog* shown()
{
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* dialog = qobject_cast<Dialog*>(widget); dialog != nullptr && dialog->isVisible()) {
            return dialog;
        }
    }
    return nullptr;
}

} // namespace

class TestRemoteInViews : public QObject
{
    Q_OBJECT

    const OwnFolders m_ownFolders{};

private slots:
    void init();
    void cleanup();

    void a_profile_is_made_and_kept();
    void a_folder_is_browsed_using_a_profile();
    void a_service_is_one_side_of_a_folder_comparison();
    void the_questions_of_a_connection_are_answered();

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<Program> m_program;
};

void TestRemoteInViews::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QDir(m_folder->path()).mkdir("settings");
    m_program = std::make_unique<Program>(m_folder->filePath("settings"), m_folder->filePath("settings.ini"));
    remote::credentials::setStore({}); // never the person's own
    places::registerScheme("sftp", [](const QString&, const places::StopRequested&) {
        return FileResult<std::shared_ptr<places::Place>>(std::make_shared<SmallPlace>());
    });
    m_program->start({});
    QTRY_VERIFY(!m_program->windows().windows().isEmpty());
}

void TestRemoteInViews::cleanup()
{
    m_program.reset();
    m_folder.reset();
    remote::ProfileSet::setCurrent({});
}

void TestRemoteInViews::a_profile_is_made_and_kept()
{
    MainWindow* window = m_program->windows().windows().first();
    QTRY_VERIFY(m_program->windows().programCommandState(command_ids::profiles, window)->enabled);
    m_program->windows().runProgramCommand(command_ids::profiles, window);
    auto* dialog = shown<ProfilesDialog>();
    QVERIFY(dialog != nullptr);
    dialog->addProfile(remote::ServiceType::Ftp);
    auto* list = dialog->findChild<QListWidget*>("profileList");
    list->currentItem()->setText("Work");
    for (QLineEdit* edit : dialog->findChildren<QLineEdit*>("host")) {
        edit->setText("ftp.example.test");
    }
    for (QLineEdit* edit : dialog->findChildren<QLineEdit*>("password")) {
        edit->setText("secret words");
    }
    dialog->accept();
    QCOMPARE(remote::ProfileSet::current()->find("work")->host, "ftp.example.test");
    QCOMPARE(remote::credentials::remembered("profile:Work")->password, "secret words");
    QFile file(m_folder->filePath("settings/profiles.json"));
    QTRY_VERIFY(file.exists());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray content = file.readAll();
    QVERIFY(content.contains("ftp.example.test"));
    QVERIFY(!content.contains("secret words"));
}

void TestRemoteInViews::a_folder_is_browsed_using_a_profile()
{
    ProfileBrowser browser(ProfileBrowser::Mode::Folder, "sftp://me@host", nullptr);
    auto* items = browser.findChild<QTreeWidget*>("items");
    QTRY_COMPARE(items->topLevelItemCount(), 1); // only the folder
    QCOMPARE(items->topLevelItem(0)->text(0), "folder");
    items->setCurrentItem(items->topLevelItem(0));
    browser.accept();
    QCOMPARE(browser.path(), "sftp://me@host/folder");
}

void TestRemoteInViews::a_service_is_one_side_of_a_folder_comparison()
{
    QDir(m_folder->path()).mkdir("local");
    SessionRecord record = m_program->sessions().defaults(SessionType::FolderCompare);
    record.paths = {"sftp://me:secret@host/", m_folder->filePath("local")};
    m_program->windows().openSession(record, SessionOrigin::New, nullptr);
    auto* view = qobject_cast<FolderCompareView*>(m_program->windows().windows().first()->currentView());
    QVERIFY(view != nullptr);
    QCOMPARE(view->sessionRecord().paths.first(), "sftp://me@host");
    QTRY_VERIFY(view->comparison().root() != nullptr);
    QTRY_COMPARE(view->comparison().root()->children.size(), 2U);
}

void TestRemoteInViews::the_questions_of_a_connection_are_answered()
{
    remote::credentials::Question login;
    login.key = "ftp://host";
    login.asksUser = true;
    auto answer = QtConcurrent::run([login] { return remote::credentials::password(login, false, {}, {}); });
    QTRY_VERIFY(shown<PasswordDialog>() != nullptr);
    auto* dialog = shown<PasswordDialog>();
    dialog->findChild<QLineEdit*>("user")->setText("me");
    dialog->findChild<QLineEdit*>("password")->setText("secret");
    dialog->accept();
    QTRY_VERIFY(answer.isFinished());
    QCOMPARE(answer.result()->user, "me");
    QCOMPARE(answer.result()->password, "secret");

    remote::trust::Question server;
    server.server = "host:22";
    server.fingerprint = "SHA256:x";
    auto trusted = QtConcurrent::run([server] { return remote::trust::isTrusted(server, {}); });
    QTRY_VERIFY(shown<TrustDialog>() != nullptr);
    // Enter does not trust it.
    QTest::keyClick(shown<TrustDialog>(), Qt::Key_Return);
    QTRY_VERIFY(trusted.isFinished());
    QVERIFY(!trusted.result());
}

QTEST_MAIN(TestRemoteInViews)
#include "test_remote_in_views.moc"
