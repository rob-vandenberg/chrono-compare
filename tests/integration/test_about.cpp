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
#include "help/licence_text.h"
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
#include <QScrollBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <memory>

// --- Version ------------------------------------------------------------
// test_about.cpp 0.4.50

// --- Version history ----------------------------------------------------
// v0.4.50: 11 pt, the buttons exactly 150 and 100 wide, the answer 16 after Check for update and 360 wide
// v0.4.49: 12 pixels between Check for update and the answer
// v0.4.48: Check for update 150 pixels wide, Close 100
// v0.4.47: As section 6 of the application requirements: sizes, colours, keys, the licence file only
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
    void the_colors_of_both_themes();
    void the_licence_has_the_keyboard_and_close_is_the_default();
    void a_missing_licence_file_gives_an_empty_field();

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
    setLicenceFileForTests({});
    setProgramScale(100);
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
    about->resize(800, 600);
    QTRY_COMPARE(about->size(), QSize(800, 600));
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
    // Only the licence file, its paragraphs flowing: no text of our own.
    QTRY_VERIFY(!about->licenceText().isEmpty());
    const QString licence = about->licenceText();
    QCOMPARE(licence, readFlowingLicence(licenceFilePath()));
    QVERIFY(licence.startsWith(QStringLiteral("GNU AFFERO GENERAL PUBLIC LICENSE Version 3, 19 November 2007")));
    for (const QString& paragraph : licence.split(QStringLiteral("\n\n"))) {
        QVERIFY(!paragraph.contains(QLatin1Char('\n')));
    }
    QStringList buttons;
    for (const QPushButton* button : about->findChildren<QPushButton*>()) {
        buttons.append(button->text());
    }
    buttons.sort();
    QCOMPARE(buttons, QStringList({"Check for update", "Close"}));
    // Its first and smallest size is 689 x 496 at 100%, centred on the main window.
    QTRY_COMPARE(about->size(), QSize(689, 496));
    QCOMPARE(about->minimumSize(), QSize(689, 496));
    QTRY_VERIFY((about->frameGeometry().center() - window()->frameGeometry().center()).manhattanLength() <= 2);
    about->accept();
}

void TestAbout::the_three_lines_are_as_high_as_the_icon()
{
    for (const int percent : {100, 200}) {
        setProgramScale(percent);
        AboutBox* about = m_program->help().showAbout(window());
        about->resize(scaledSize(689), scaledSize(496));
        QVERIFY(QTest::qWaitForWindowExposed(about));
        const auto* icon = about->findChild<QLabel*>(QStringLiteral("program-icon"));
        const auto* name = about->findChild<QLabel*>(QStringLiteral("name-line"));
        const auto* copyright = about->findChild<QLabel*>(QStringLiteral("copyright-line"));
        const auto* link = about->findChild<QLabel*>(QStringLiteral("link-line"));
        const auto* licence = about->findChild<QPlainTextEdit*>(QStringLiteral("licence"));
        const auto* bar = about->findChild<QScrollBar*>(QStringLiteral("licence-scroll-bar"));
        const auto buttons = about->findChildren<QPushButton*>();
        QVERIFY(icon && name && copyright && link && licence && bar && buttons.size() == 2);
        const auto at = [about](const QWidget* widget) { return widget->mapTo(about, QPoint(0, 0)); };
        const QString scale = QString::number(percent);
        QTRY_COMPARE(at(icon), QPoint(scaledSize(18), scaledSize(18)));
        QCOMPARE(icon->size(), QSize(scaledSize(80), scaledSize(80)));
        QCOMPARE(at(name).x() - (at(icon).x() + icon->width()), scaledSize(18));
        // Line 1 with the icon's top, line 3 with its bottom, line 2 halfway.
        QCOMPARE(at(name).y(), at(icon).y());
        QCOMPARE(at(link).y() + link->height(), at(icon).y() + icon->height());
        const double middle = (at(name).y() + name->height() / 2.0 + at(link).y() + link->height() / 2.0) / 2.0;
        QVERIFY2(std::abs(at(copyright).y() + copyright->height() / 2.0 - middle) <= 1.0, qPrintable(scale));
        QCOMPARE(name->font().pointSizeF(), copyright->font().pointSizeF() * 1.4);
        QVERIFY(name->font().bold());
        // The licence field, then 6 pixels, then the scroll bar, outside the field's border.
        QCOMPARE(at(licence), QPoint(scaledSize(18), at(icon).y() + icon->height() + scaledSize(18)));
        QCOMPARE(licence->size(), QSize(scaledSize(629), scaledSize(302)));
        QCOMPARE(at(bar), QPoint(at(licence).x() + licence->width() + scaledSize(6), at(licence).y()));
        QCOMPARE(bar->size(), QSize(scaledSize(18), scaledSize(302)));
        QVERIFY(bar->isVisible());
        QCOMPARE(licence->document()->documentMargin(), double(scaledSize(12)));
        for (const QPushButton* button : buttons) {
            QCOMPARE(button->height(), scaledSize(36));
            QCOMPARE(button->width(), scaledSize(button->text() == QStringLiteral("Close") ? 100 : 150));
            QCOMPARE(at(button).y(), at(licence).y() + licence->height() + scaledSize(24));
            QCOMPARE(about->height() - (at(button).y() + button->height()), scaledSize(18));
        }
        const QLabel* answer = about->answerLabel();
        const QPushButton* check = about->checkButton();
        QCOMPARE(at(answer).x() - (at(check).x() + check->width()), scaledSize(16));
        QCOMPARE(answer->width(), scaledSize(360));
        QVERIFY(answer->wordWrap());
        QCOMPARE(copyright->font().pointSizeF(), scaledFont([] { QFont f; f.setPointSizeF(11); return f; }()).pointSizeF());
        // Made bigger, only the licence field grows.
        about->resize(scaledSize(889), scaledSize(696));
        QTRY_COMPARE(licence->size(), QSize(scaledSize(829), scaledSize(502)));
        QCOMPARE(at(icon), QPoint(scaledSize(18), scaledSize(18)));
        about->close();
    }
}

void TestAbout::the_colors_of_both_themes()
{
    AboutBox* about = m_program->help().showAbout(window());
    QVERIFY(QTest::qWaitForWindowExposed(about));
    QTRY_VERIFY(!about->licenceText().isEmpty());
    const auto* licence = about->findChild<QPlainTextEdit*>(QStringLiteral("licence"));
    const auto* link = about->findChild<QLabel*>(QStringLiteral("link-line"));
    const auto colorAt = [about](const QWidget* widget, QPoint point) {
        return QColor(about->grab().toImage().pixel(widget->mapTo(about, point))).name().toUpper();
    };
    struct Expected
    {
        Theme theme;
        QString window, licence, border, link;
    };
    for (const Expected& expected : {Expected{Theme::Dark, "#2B2D30", "#1F2124", "#222427", "#5A88B5"},
                                     Expected{Theme::Light, "#EFEFEF", "#FFFFFF", "#B8B8B8", "#5E8ABE"}}) {
        m_program->appearance().setTheme(expected.theme);
        QTRY_COMPARE(colorAt(about, QPoint(2, 2)), expected.window);
        QCOMPARE(colorAt(licence, QPoint(licence->width() - 3, licence->height() - 3)), expected.licence);
        QCOMPARE(colorAt(licence, QPoint(licence->width() / 2, 0)), expected.border);
        QVERIFY(link->text().contains(expected.link, Qt::CaseInsensitive));
    }
    about->close();
}

void TestAbout::the_licence_has_the_keyboard_and_close_is_the_default()
{
    AboutBox* about = m_program->help().showAbout(window());
    QVERIFY(QTest::qWaitForWindowExposed(about));
    QTRY_VERIFY(!about->licenceText().isEmpty());
    auto* licence = about->findChild<QPlainTextEdit*>(QStringLiteral("licence"));
    const auto* bar = about->findChild<QScrollBar*>(QStringLiteral("licence-scroll-bar"));
    QTRY_COMPARE(QApplication::focusWidget(), licence);
    for (const QPushButton* button : about->findChildren<QPushButton*>()) {
        QCOMPARE(button->isDefault(), button->text() == QStringLiteral("Close"));
    }
    QTRY_VERIFY(bar->maximum() > 0);
    QTest::keyClick(licence, Qt::Key_Down);
    QCOMPARE(bar->value(), bar->singleStep());
    QTest::keyClick(licence, Qt::Key_PageDown);
    QCOMPARE(bar->value(), bar->singleStep() + bar->pageStep());
    QTest::keyClick(licence, Qt::Key_End);
    QCOMPARE(bar->value(), bar->maximum());
    QCOMPARE(licence->verticalScrollBar()->value(), bar->maximum());
    QTest::keyClick(licence, Qt::Key_Home);
    QCOMPARE(bar->value(), 0);
    QTest::keyClick(licence, Qt::Key_Escape);
    QTRY_VERIFY(!about->isVisible());
}

void TestAbout::a_missing_licence_file_gives_an_empty_field()
{
    setLicenceFileForTests(m_folder->filePath(QStringLiteral("no-such-licence")));
    AboutBox* about = m_program->help().showAbout(window());
    QSignalSpy shown(about, &AboutBox::licenceShown);
    QVERIFY(QTest::qWaitForWindowExposed(about));
    QTRY_COMPARE(shown.count(), 1);
    QVERIFY(about->licenceText().isEmpty());
    about->close();
}

QTEST_MAIN(TestAbout)
#include "test_about.moc"
