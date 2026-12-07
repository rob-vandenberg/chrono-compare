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
#include "frame/command_ids.h"
#include "frame/command_bars.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "help/about_box.h"
#include "help/help_commands.h"
#include "sessions/program.h"
#include "settings/appearance.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "update/updater.h"
#include "version.h"

#include <QAction>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <memory>

// --- Version ------------------------------------------------------------
// test_about.cpp 0.4.46

// --- Version history ----------------------------------------------------
// v0.4.46: 15 pixels from the icon to the text, 17 to the licence, the icon in the middle of the lines
// v0.4.45: 13 pixels between the icon and the licence text
// v0.4.44: The three lines beside the icon are as high as the icon
// v0.4.40: Initial release: the About window

using namespace chrono_compare;

class TestAbout : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void a_copy_not_from_a_package_says_so_in_the_about_window();
    void f1_opens_one_about_window_that_is_a_window();
    void the_about_window_has_the_size_the_text_and_the_icon_of_the_chrono_programs();
    void the_three_lines_are_as_high_as_the_icon();

private:
    MainWindow* window() const { return m_program->windows().windows().last(); }

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<Program> m_program;
};

void TestAbout::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

void TestAbout::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_program = std::make_unique<Program>(m_folder->path(), m_folder->filePath(QStringLiteral("settings.ini")));
    // Nothing goes to the network.
    m_program->windows().settings().setValue(update_settings::frequency, static_cast<int>(CheckFrequency::Never));
    m_program->start({});
    QTRY_VERIFY(!m_program->windows().windows().isEmpty());
}

void TestAbout::cleanup()
{
    m_program.reset();
}

void TestAbout::a_copy_not_from_a_package_says_so_in_the_about_window()
{
    // The test program does not run from the package's folder, so no request goes to GitHub.
    m_program->updater().setInstallKindForTests(InstallKind::None);
    AboutBox* about = m_program->help().showAbout(window());
    about->checkButton()->click();
    QCOMPARE(m_program->updater().state(), Updater::State::NotInstalled);
    QVERIFY(about->answerLabel()->text().contains(QStringLiteral("not installed from a package")));
    QVERIFY(about->checkButton()->isEnabled());
    about->accept();
}

void TestAbout::f1_opens_one_about_window_that_is_a_window()
{
    QAction* action = window()->commandBars().action(command_ids::about);
    QCOMPARE(action->shortcut(), QKeySequence(Qt::Key_F1));
    action->trigger();
    AboutBox* about = m_program->help().aboutBox();
    QVERIFY(about != nullptr);
    QVERIFY(about->isVisible());
    QCOMPARE(m_program->help().showAbout(window()), about);
    QCOMPARE(about->findChildren<QPushButton*>().size(), 2);
    QVERIFY(QTest::qWaitForWindowExposed(about));
    QCOMPARE(about->windowTitle(), QStringLiteral("About Chrono Compare"));
    // A window: it can be resized, unlike a dialog box.
    QVERIFY(about->minimumSize() != about->maximumSize());
    QVERIFY(about->windowFlags() & Qt::WindowMaximizeButtonHint);
    about->move(40, 50);
    about->resize(500, 400);
    QTRY_COMPARE(about->size(), QSize(500, 400));
    about->accept();
    QVERIFY(m_program->windows().settings().contains(QStringLiteral("about/geometry")));
}

void TestAbout::the_about_window_has_the_size_the_text_and_the_icon_of_the_chrono_programs()
{
    AboutBox* about = m_program->help().showAbout(window());
    QVERIFY(QTest::qWaitForWindowExposed(about));
    QStringList texts;
    for (const QLabel* label : about->findChildren<QLabel*>()) {
        texts.append(label->text());
    }
    QVERIFY(texts.contains(QStringLiteral("Chrono Compare %1").arg(programVersion())));
    QVERIFY(texts.contains(QStringLiteral("Copyright © 2026 Rob Vandenberg")));
    QVERIFY(texts.join(QLatin1Char(' ')).contains(QStringLiteral("github.com/rob-vandenberg/chrono-compare")));
    const QString licence = about->licenceText();
    QVERIFY(licence.contains(QStringLiteral("GNU AFFERO GENERAL PUBLIC LICENSE")));
    QVERIFY(licence.startsWith(QStringLiteral("Chrono Compare %1: GNU Affero General Public License, version 3")
                                   .arg(programVersion())));
    // Paragraphs flow: no line of the file's own breaks inside a paragraph.
    for (const QString& paragraph : licence.split(QStringLiteral("\n\n"))) {
        QVERIFY(!paragraph.contains(QLatin1Char('\n')));
    }
    QStringList buttons;
    for (const QPushButton* button : about->findChildren<QPushButton*>()) {
        buttons.append(button->text());
    }
    QCOMPARE(buttons, QStringList({"Check for update", "Close"}));
    // Its first size is 560 x 440 at 100%, centred on the main window.
    QTRY_COMPARE(about->size(), QSize(560, 440));
    QTRY_VERIFY((about->frameGeometry().center() - window()->frameGeometry().center()).manhattanLength() <= 2);
    about->accept();
}

void TestAbout::the_three_lines_are_as_high_as_the_icon()
{
    for (const int percent : {100, 200}) {
        setProgramScale(percent);
        AboutBox* about = m_program->help().showAbout(window());
        QVERIFY(QTest::qWaitForWindowExposed(about));
        const auto* icon = about->findChild<QLabel*>(QStringLiteral("program-icon"));
        const auto* name = about->findChild<QLabel*>(QStringLiteral("name-line"));
        const auto* copyright = about->findChild<QLabel*>(QStringLiteral("copyright-line"));
        const auto* link = about->findChild<QLabel*>(QStringLiteral("link-line"));
        QVERIFY(icon && name && copyright && link);
        const auto top = [about](const QWidget* widget) { return widget->mapTo(about, QPoint(0, 0)).y(); };
        const auto left = [about](const QWidget* widget) { return widget->mapTo(about, QPoint(0, 0)).x(); };
        // The icon in the middle of the three lines, which are as high as the icon when they fit.
        QTRY_VERIFY(name->isVisible());
        const double linesMiddle = (top(name) + top(link) + link->height()) / 2.0;
        QVERIFY(std::abs(top(icon) + icon->height() / 2.0 - linesMiddle) <= 1.0);
        QVERIFY(top(name) <= top(icon));
        QVERIFY(top(link) + link->height() >= top(icon) + icon->height());
        QCOMPARE(left(name) - (left(icon) + icon->width()), scaledSize(15));
        const double middle = (top(name) + name->height() / 2.0 + top(link) + link->height() / 2.0) / 2.0;
        QVERIFY2(std::abs(top(copyright) + copyright->height() / 2.0 - middle) <= 1.0, qPrintable(QString::number(percent)));
        const auto* licence = about->findChild<QPlainTextEdit*>();
        QVERIFY(licence);
        QCOMPARE(top(licence) - (top(icon) + icon->height()), scaledSize(17));
        about->close();
    }
    setProgramScale(100);
}

QTEST_MAIN(TestAbout)
#include "test_about.moc"
