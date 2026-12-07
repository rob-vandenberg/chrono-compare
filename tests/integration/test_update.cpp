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
#include "frame/tab_options.h"
#include "frame/window_manager.h"
#include "help/about_box.h"
#include "sessions/program.h"
#include "settings/appearance.h"
#include "settings/settings_section.h"
#include "settings/settings_window.h"
#include "update/update_available_dialog.h"
#include "update/update_offers.h"
#include "update/updater.h"

#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

// --- Version ------------------------------------------------------------
// test_update.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the update function; a cancelled exit after Restart

using namespace chrono_compare;

namespace {

// GitHub's list with one release above every version this program will have for a long time, carrying both packages.
QByteArray newerRelease(const QString& sha256)
{
    const QString file = QStringLiteral("{\"name\":\"chrono-compare-99.0.0-%1\",\"browser_download_url\":"
                                        "\"https://github.com/x/chrono-compare-99.0.0-%1\",\"digest\":\"sha256:%2\",\"size\":5}");
    return QStringLiteral("[{\"tag_name\":\"99.0.0\",\"html_url\":"
                          "\"https://github.com/rob-vandenberg/chrono-compare/releases/tag/99.0.0\",\"assets\":[%1,%2]}]")
        .arg(file.arg(QStringLiteral("amd64.deb"), sha256), file.arg(QStringLiteral("x86_64.rpm"), sha256))
        .toUtf8();
}

const QString someFingerprint = QStringLiteral("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");

} // namespace

class TestUpdate : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void a_newer_release_is_offered_with_download_skip_and_cancel();
    void the_offer_appears_once_over_the_active_main_window();
    void a_changed_file_is_never_installed();
    void after_the_install_close_closes_the_box_and_restart_the_program();
    void a_cancelled_exit_after_restart_never_restarts_later();
    void the_install_is_known_from_the_package_folder_only();
    void settings_general_has_check_for_updates_daily_by_default();
    void the_update_never_asks_the_network_in_these_tests();

private:
    MainWindow* window() const { return m_program->windows().windows().last(); }

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<Program> m_program;
};

void TestUpdate::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

void TestUpdate::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_program = std::make_unique<Program>(m_folder->path(), m_folder->filePath(QStringLiteral("settings.ini")));
    // Nothing goes to the network: the automatic check is off, and the answers are given by the tests.
    m_program->windows().settings().setValue(update_settings::frequency, static_cast<int>(CheckFrequency::Never));
    m_program->start({});
    QTRY_VERIFY(!m_program->windows().windows().isEmpty());
    m_program->updater().setInstallKindForTests(InstallKind::Deb);
}

void TestUpdate::cleanup()
{
    m_program.reset();
}

void TestUpdate::a_newer_release_is_offered_with_download_skip_and_cancel()
{
    window()->show();
    QVERIFY(QTest::qWaitForWindowExposed(window()));
    Updater& updater = m_program->updater();
    updater.answerForTests(newerRelease(someFingerprint), true);
    QCOMPARE(updater.state(), Updater::State::Available);
    QCOMPARE(updater.newVersion(), QStringLiteral("99.0.0"));
    UpdateAvailableDialog* dialog = m_program->updateOffers().dialog();
    QVERIFY(dialog != nullptr);
    QTRY_VERIFY(dialog->isVisible());
    QCOMPARE(dialog->windowTitle(), QStringLiteral("Update available"));
    QVERIFY(dialog->downloadButton()->isVisible());
    QVERIFY(dialog->downloadButton()->isDefault());
    QVERIFY(dialog->skipButton()->isVisible());
    QVERIFY(!dialog->installButton()->isVisible());
    QStringList texts;
    for (const QLabel* label : dialog->findChildren<QLabel*>()) {
        texts.append(label->text());
    }
    QVERIFY(texts.join(QLatin1Char(' ')).contains(QStringLiteral("What is new in Chrono Compare 99.0.0")));
    // Skip this update: the automatic check never offers it again, a check by hand does.
    dialog->skipButton()->click();
    QVERIFY(!dialog->isVisible());
    updater.answerForTests(newerRelease(someFingerprint), false);
    QCOMPARE(updater.state(), Updater::State::Idle);
    updater.answerForTests(newerRelease(someFingerprint), true);
    QCOMPARE(updater.state(), Updater::State::Available);
    // Cancel: put aside until the next check.
    dialog->reject();
    QCOMPARE(updater.state(), Updater::State::Idle);
    QVERIFY(!dialog->isVisible());
}

void TestUpdate::the_offer_appears_once_over_the_active_main_window()
{
    MainWindow* first = window();
    MainWindow* second = m_program->windows().openWindow();
    for (MainWindow* each : {first, second}) {
        each->show();
        QVERIFY(QTest::qWaitForWindowExposed(each));
    }
    Updater& updater = m_program->updater();
    updater.answerForTests(newerRelease(someFingerprint), true);
    UpdateAvailableDialog* dialog = m_program->updateOffers().dialog();
    QVERIFY(dialog != nullptr);
    QTRY_VERIFY(dialog->isVisible());
    QCOMPARE(dialog->parentWidget(), UpdateOffers::activeMainWindow(m_program->windows()));
    // A second offer brings the same window forward; no second window is made.
    updater.answerForTests(newerRelease(someFingerprint), true);
    int boxes = 0;
    for (const MainWindow* each : {first, second}) {
        boxes += static_cast<int>(each->findChildren<UpdateAvailableDialog*>().size());
    }
    QCOMPARE(boxes, 1);
    QCOMPARE(m_program->updateOffers().dialog(), dialog);
    dialog->reject();
    QVERIFY(!dialog->isVisible());
}

void TestUpdate::a_changed_file_is_never_installed()
{
    Updater& updater = m_program->updater();
    updater.answerForTests(newerRelease(someFingerprint), true);
    const QString path = m_folder->filePath(QStringLiteral("chrono-compare-99.0.0-amd64.deb"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("other");
    file.close();
    QVERIFY(Updater::fingerprintOf(path) != someFingerprint);
    updater.downloadedForTests(path);
    updater.install();
    // The file is read off the thread that draws the window.
    QTRY_COMPARE(updater.state(), Updater::State::Available);
    QVERIFY(updater.problem().contains(QStringLiteral("not installed")));
    m_program->updateOffers().dialog()->reject();
}

void TestUpdate::after_the_install_close_closes_the_box_and_restart_the_program()
{
    Updater& updater = m_program->updater();
    updater.setInstallKindForTests(InstallKind::Rpm);
    updater.answerForTests(newerRelease(someFingerprint), true);
    UpdateAvailableDialog dialog(updater);
    // A refused password: the file stays, Install can be tried again.
    updater.installAnsweredForTests(false, QStringLiteral("Not authorized"));
    QCOMPARE(updater.state(), Updater::State::Downloaded);
    QVERIFY(dialog.problemLabel()->text().contains(QStringLiteral("Not authorized")));
    QVERIFY(dialog.installButton()->isEnabled());
    updater.installAnsweredForTests(true, {});
    QCOMPARE(updater.state(), Updater::State::Installed);
    QVERIFY(!dialog.restartButton()->isHidden());
    QSignalSpy quit(&updater, &Updater::quitRequested);
    // Nothing closes the test's windows: the program's own reaction is cut off.
    updater.disconnect(&m_program->updateOffers());
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    // Close: only the box closes; the update stays installed, Restart still to come.
    dialog.reject();
    QVERIFY(!dialog.isVisible());
    QCOMPARE(quit.count(), 0);
    QVERIFY(!updater.restartArmedForTests());
    QCOMPARE(updater.state(), Updater::State::Installed);
    dialog.show();
    dialog.restartButton()->click();
    QCOMPARE(quit.count(), 1);
    QVERIFY(updater.restartArmedForTests());
    dialog.reject();
}

void TestUpdate::a_cancelled_exit_after_restart_never_restarts_later()
{
    Updater& updater = m_program->updater();
    updater.answerForTests(newerRelease(someFingerprint), true);
    updater.installAnsweredForTests(true, {});
    QCOMPARE(updater.state(), Updater::State::Installed);
    // Two windows: closing them asks first, and the person answers No.
    m_program->windows().openWindow();
    TabOptions options = m_program->windows().tabOptions();
    options.warnWhenClosingMultipleWindows = true;
    m_program->windows().setTabOptions(options);
    QTimer::singleShot(0, qApp, [] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        QVERIFY(box != nullptr);
        box->button(QMessageBox::No)->click();
    });
    updater.restart();
    QCOMPARE(m_program->windows().windows().size(), 2);
    QVERIFY(!updater.restartArmedForTests());
    updater.cancelRestart();
    QVERIFY(!updater.restartArmedForTests());
    // Restart asked again: armed until the exit says otherwise.
    updater.disconnect(&m_program->updateOffers());
    updater.restart();
    QVERIFY(updater.restartArmedForTests());
    updater.cancelRestart();
}

void TestUpdate::the_install_is_known_from_the_package_folder_only()
{
    const QString packaged = QStringLiteral("/opt/chrono-compare");
    QCOMPARE(Updater::installKindFrom(packaged, true, false), InstallKind::Deb);
    QCOMPARE(Updater::installKindFrom(packaged, false, true), InstallKind::Rpm);
    QCOMPARE(Updater::installKindFrom(packaged, false, false), InstallKind::None);
    QCOMPARE(Updater::installKindFrom(QStringLiteral("/home/someone/build/src/app"), true, false), InstallKind::None);
}

void TestUpdate::settings_general_has_check_for_updates_daily_by_default()
{
    m_program->windows().settings().remove(update_settings::frequency);
    SettingsWindow* settings = m_program->showSettings(window(), QStringLiteral("general"));
    SettingsSection* section = settings->section(QStringLiteral("general"));
    section->load();
    auto* choice = section->findChildren<QComboBox*>().last();
    QStringList values;
    for (int index = 0; index < choice->count(); ++index) {
        values.append(choice->itemText(index));
    }
    QCOMPARE(values, QStringList({"Daily", "Weekly", "Monthly", "Never"}));
    QCOMPARE(choice->currentText(), QStringLiteral("Daily"));
    choice->setCurrentIndex(3);
    section->apply();
    QCOMPARE(m_program->windows().settings().value(update_settings::frequency).toInt(),
             static_cast<int>(CheckFrequency::Never));
    section->showDefaults();
    QCOMPARE(choice->currentText(), QStringLiteral("Daily"));
    settings->reject();
}

void TestUpdate::the_update_never_asks_the_network_in_these_tests()
{
    // A copy not run from the package's folder is no install at all, and "Never" is never due.
    Updater& updater = m_program->updater();
    updater.setInstallKindForTests(InstallKind::None);
    updater.checkNow();
    QCOMPARE(updater.state(), Updater::State::NotInstalled);
    QVERIFY(!isCheckDue(CheckFrequency::Never, {}, QDateTime::currentDateTimeUtc()));
}

QTEST_MAIN(TestUpdate)
#include "test_update.moc"
