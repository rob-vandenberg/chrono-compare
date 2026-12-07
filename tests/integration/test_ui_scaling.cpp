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
#include "frame/command_icon.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "sessions/program.h"
#include "hex/hex_metrics.h"
#include "settings/appearance.h"
#include "settings/exact_font.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "settings/settings_window.h"
#include "settings/theme.h"
#include "text/text_metrics.h"
#include "text/text_pane.h"
#include "text/text_pane_settings.h"

#include <QAbstractButton>
#include <QApplication>
#include <QBoxLayout>
#include <QDir>
#include <QFile>
#include <QFontDialog>
#include <QFontInfo>
#include <QHeaderView>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QRegularExpression>
#include <QSettings>
#include <QTabBar>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

#include <memory>

// --- Version ------------------------------------------------------------
// test_ui_scaling.cpp 0.2.35

// --- Version history ----------------------------------------------------
// v0.2.35: Menus #35383B
// v0.2.34: The color of menus, scaling up to 200%
// v0.1.24: The Hex pane, the arrow of a full toolbar
// v0.1.23: Initial release

using namespace chrono_compare;

namespace {

const QString words = QStringLiteral("The quick brown fox jumps over the lazy dog 0123456789");

double widthOf(const QFont& font)
{
    return QFontMetricsF(font).horizontalAdvance(words);
}

void settle()
{
    for (int i = 0; i < 5; ++i) {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
}

} // namespace

class TestUiScaling : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { setUpApplication(); }
    void init();
    void cleanup();
    void every_step_is_another_size_of_text_data();
    void every_step_is_another_size_of_text();
    void the_text_is_as_before_at_100();
    void a_font_that_is_no_font_gives_nothing();
    void sizes_follow_and_come_back();
    void the_person_s_column_and_window_follow_and_come_back();
    void the_toolbar_s_icons_follow();
    void the_text_of_a_tab_is_whole();
    void the_windows_come_back_exactly();
    void nothing_is_cut_off_data();
    void nothing_is_cut_off();
    void the_columns_of_the_hex_pane_grow_evenly();
    void the_arrow_of_a_full_toolbar_follows_the_theme();
    void the_copies_of_fonts_are_not_offered();
    void menus_have_their_own_color_in_the_dark_theme_only();
    void scaling_goes_from_50_to_200();

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<Program> m_program;
};

void TestUiScaling::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    const QDir folder(m_folder->path());
    QVERIFY(folder.mkpath(QStringLiteral("left/sub")) && folder.mkpath(QStringLiteral("right")));
    m_program = std::make_unique<Program>(folder.filePath(QStringLiteral("settings")),
                                          folder.filePath(QStringLiteral("settings.ini")));
    m_program->start({.arguments = {folder.filePath(QStringLiteral("left")), folder.filePath(QStringLiteral("right"))},
                      .folder = m_folder->path()});
    QTRY_VERIFY(!m_program->windows().windows().isEmpty());
}

void TestUiScaling::cleanup()
{
    m_program->appearance().setScale(100);
    settle();
    m_program.reset();
    m_folder.reset();
}

void TestUiScaling::every_step_is_another_size_of_text_data()
{
    QTest::addColumn<QFont>("font");
    QFont bold = programFontAtFullSize();
    bold.setBold(true);
    QFont title = programFontAtFullSize();
    title.setPointSizeF(title.pointSizeF() * 1.15);
    QTest::newRow("program") << programFontAtFullSize();
    QTest::newRow("bold") << bold;
    QTest::newRow("title") << title;
    QTest::newRow("editor") << TextPaneSettings::defaultFont();
}

void TestUiScaling::every_step_is_another_size_of_text()
{
    QFETCH(QFont, font);
    const double atFullSize = widthOf(font);
    const double heightAtFullSize = QFontMetricsF(font).height();
    double before = 0;
    for (int percent = 75; percent <= 150; percent += 5) {
        m_program->appearance().setScale(percent);
        const QFont scaled = scaledFont(font);
        const double exact = atFullSize * percent / 100.0;
        QVERIFY2(std::abs(widthOf(scaled) - exact) < exact * 0.012,
                 qPrintable(QStringLiteral("%1%: %2 and not %3").arg(percent).arg(widthOf(scaled)).arg(exact)));
        QVERIFY(std::abs(QFontMetricsF(scaled).height() - heightAtFullSize * percent / 100.0) < 0.5);
        QVERIFY(widthOf(scaled) > before);
        QCOMPARE(scaled.bold(), font.bold());
        before = widthOf(scaled);
    }
}

void TestUiScaling::the_text_is_as_before_at_100()
{
    m_program->appearance().setScale(135);
    m_program->appearance().setScale(100);
    QCOMPARE(QApplication::font().family(), QStringLiteral("Noto Sans"));
    QCOMPARE(QFontInfo(QApplication::font()).pixelSize(), QFontInfo(programFontAtFullSize()).pixelSize());
    QCOMPARE(scaledFont(TextPaneSettings::defaultFont()), TextPaneSettings::defaultFont());
}

void TestUiScaling::a_font_that_is_no_font_gives_nothing()
{
    QCOMPARE(unitsOfFont({}), 0);
    QCOMPARE(unitsOfFont(QByteArray(300, '\xff')), 0);
    QVERIFY(fontWithUnits(QByteArray(300, '\xff'), 900, QStringLiteral("x")).isEmpty());
    QFile file(QStringLiteral(":/fonts/NotoSans-Bold.ttf"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray whole = file.readAll();
    QCOMPARE(unitsOfFont(fontWithUnits(whole, 900, QStringLiteral("x"))), 900);
    QCOMPARE(unitsOfFont(whole.left(2000)), 0);
}

void TestUiScaling::sizes_follow_and_come_back()
{
    QWidget widget;
    auto* layout = new QVBoxLayout(&widget);
    setScaledMargins(layout, {20, 4, 2, 0});
    setScaledSpacing(layout, 12);
    setScaledMinimumWidth(&widget, 110);
    addScaledSpacing(layout, 16);
    for (const int percent : {150, 75, 110, 100}) {
        m_program->appearance().setScale(percent);
        QCOMPARE(layout->contentsMargins().left(), qRound(20 * percent / 100.0));
        QCOMPARE(layout->contentsMargins().bottom(), 0);
        QCOMPARE(layout->spacing(), qRound(12 * percent / 100.0));
        QCOMPARE(widget.minimumWidth(), qRound(110 * percent / 100.0));
        QCOMPARE(layout->itemAt(0)->sizeHint().height(), qRound(16 * percent / 100.0));
    }
}

void TestUiScaling::the_person_s_column_and_window_follow_and_come_back()
{
    QTreeWidget tree;
    tree.setColumnCount(2);
    setScaledSection(tree.header(), 0, 170);
    setScaledWindowSize(&tree, {300, 200});
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    tree.header()->resizeSection(0, 133);
    tree.resize(317, 203);
    settle();
    for (int percent = 105; percent <= 150; percent += 5) {
        m_program->appearance().setScale(percent);
        settle();
        QCOMPARE(tree.header()->sectionSize(0), qRound(133 * percent / 100.0));
    }
    QCOMPARE(tree.size(), QSize(qRound(317 * 1.5), qRound(203 * 1.5)));
    m_program->appearance().setScale(100);
    settle();
    QCOMPARE(tree.header()->sectionSize(0), 133);
    QCOMPARE(tree.size(), QSize(317, 203));
}

void TestUiScaling::the_toolbar_s_icons_follow()
{
    const auto* bar = m_program->windows().windows().first()->findChild<QToolBar*>();
    QCOMPARE(bar->iconSize(), QSize(22, 22));
    m_program->appearance().setScale(150);
    QCOMPARE(bar->iconSize(), QSize(33, 33));
}

void TestUiScaling::the_text_of_a_tab_is_whole()
{
    MainWindow* window = m_program->windows().windows().first();
    window->resize(1500, 700);
    m_program->startAgain({.arguments = {}, .folder = m_folder->path()});
    settle();
    auto* bar = window->findChild<QTabBar*>();
    QVERIFY(bar != nullptr && bar->count() > 0);
    struct Bar : QTabBar
    {
        using QTabBar::initStyleOption;
    };
    for (int percent = 75; percent <= 200; percent += 5) {
        m_program->appearance().setScale(percent);
        settle();
        for (int index = 0; index < bar->count(); ++index) {
            QStyleOptionTab option;
            (bar->*(&Bar::initStyleOption))(&option, index);
            QVERIFY2(option.text == bar->tabText(index),
                     qPrintable(QStringLiteral("%1%: %2").arg(percent).arg(option.text)));
            QCOMPARE(bar->iconSize().width(), qRound(16 * percent / 100.0));
        }
    }
}

void TestUiScaling::the_windows_come_back_exactly()
{
    MainWindow* window = m_program->windows().windows().first();
    window->resize(1500, 800);
    SettingsWindow* settings = m_program->showSettings(window);
    settle();
    const auto measured = [&] {
        QList<QRect> all;
        for (const QWidget* top : {static_cast<QWidget*>(window), static_cast<QWidget*>(settings)}) {
            const QList<QWidget*> widgets = top->findChildren<QWidget*>();
            for (const QWidget* widget : widgets) {
                if (widget->isVisible()) {
                    all.append(widget->geometry());
                }
            }
        }
        return all;
    };
    const QList<QRect> before = measured();
    QVERIFY(before.size() > 50);
    for (const int percent : {105, 110, 115, 130, 150, 125, 90, 75, 100}) {
        m_program->appearance().setScale(percent);
        settle();
    }
    QTRY_COMPARE(measured(), before);
}

void TestUiScaling::nothing_is_cut_off_data()
{
    QTest::addColumn<int>("percent");
    for (const int percent : {75, 90, 100, 110, 125, 150}) {
        QTest::newRow(QByteArray::number(percent).constData()) << percent;
    }
}

void TestUiScaling::nothing_is_cut_off()
{
    QFETCH(int, percent);
    MainWindow* window = m_program->windows().windows().first();
    window->resize(1900, 1000);
    SettingsWindow* settings = m_program->showSettings(window);
    settle();
    m_program->appearance().setScale(percent);
    settle();
    int checked = 0;
    for (const QWidget* top : {static_cast<QWidget*>(window), static_cast<QWidget*>(settings)}) {
        const QList<QAbstractButton*> buttons = top->findChildren<QAbstractButton*>();
        for (const QAbstractButton* button : buttons) {
            if (button->isVisible() && !button->text().isEmpty()) {
                ++checked;
                QVERIFY2(button->width() >= button->minimumSizeHint().width()
                             && button->height() >= button->minimumSizeHint().height(),
                         qPrintable(button->text()));
            }
        }
    }
    QVERIFY(checked > 10);
}

void TestUiScaling::the_columns_of_the_hex_pane_grow_evenly()
{
    const HexViewOptions options;
    constexpr qint64 size = 100000;
    constexpr qint64 rowLength = 16;
    const HexMetrics atFullSize(options, size, rowLength);
    for (int percent = 75; percent <= 150; percent += 5) {
        m_program->appearance().setScale(percent);
        const HexMetrics metrics(options, size, rowLength);
        QCOMPARE(metrics.totalWidth(), qRound(atFullSize.totalWidth() * percent / 100.0));
        for (qint64 column = 0; column < rowLength; ++column) {
            QCOMPARE(metrics.hexX(column), qRound(atFullSize.hexX(column) * percent / 100.0));
            QCOMPARE(metrics.textX(column), qRound(atFullSize.textX(column) * percent / 100.0));
            bool inText = false;
            QCOMPARE(metrics.columnAt(metrics.hexX(column) + 1, inText), column);
            QVERIFY(!inText);
            QCOMPARE(metrics.columnAt(metrics.textX(column) + 1, inText), column);
            QVERIFY(inText);
        }
    }
}

void TestUiScaling::the_arrow_of_a_full_toolbar_follows_the_theme()
{
    MainWindow* window = m_program->windows().windows().first();
    window->resize(500, 500);
    const auto* arrow = window->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    QVERIFY(arrow != nullptr);
    QTRY_VERIFY(arrow->isVisible());
    m_program->appearance().setTheme(Theme::Light);
    const QImage light = arrow->icon().pixmap(QSize(24, 24), 1.0).toImage();
    QCOMPARE(light, artIcon(QStringLiteral("toolbar-more")).pixmap(QSize(24, 24), 1.0).toImage());
    m_program->appearance().setTheme(Theme::Dark);
    QVERIFY(arrow->icon().pixmap(QSize(24, 24), 1.0).toImage() != light);
    const int width = arrow->width();
    m_program->appearance().setScale(150);
    settle();
    QVERIFY(arrow->width() > width);
}

void TestUiScaling::the_copies_of_fonts_are_not_offered()
{
    m_program->appearance().setScale(110);
    QFontDialog dialog;
    hideExactFonts(dialog);
    const auto* list = dialog.findChild<QListView*>();
    QVERIFY(list != nullptr);
    int hidden = 0;
    for (int row = 0; row < list->model()->rowCount(); ++row) {
        const QString name = list->model()->index(row, 0).data().toString();
        if (name.contains(QRegularExpression(QStringLiteral("^Noto Sans( Mono)? \\d+u")))) {
            QVERIFY2(list->isRowHidden(row), qPrintable(name));
            ++hidden;
        }
    }
    QVERIFY(hidden > 0);
}

void TestUiScaling::menus_have_their_own_color_in_the_dark_theme_only()
{
    const QColor menuColor(0x35, 0x38, 0x3b);
    const auto backgroundOf = [] {
        QMenu menu;
        menu.addAction(QStringLiteral("Open"));
        menu.adjustSize();
        const QImage image = menu.grab().toImage();
        return image.pixelColor(image.width() - 3, image.height() / 2);
    };
    m_program->appearance().setTheme(Theme::Dark);
    QCOMPARE(backgroundOf(), menuColor);
    m_program->appearance().setScale(200);
    settle();
    QCOMPARE(backgroundOf(), menuColor);
    m_program->appearance().setTheme(Theme::Light);
    QVERIFY(backgroundOf() != menuColor);
    QVERIFY(backgroundOf().lightness() > 200);
}

void TestUiScaling::scaling_goes_from_50_to_200()
{
    QCOMPARE(smallestProgramScale, 50);
    QCOMPARE(largestProgramScale, 200);
    m_program->appearance().setScale(400);
    QCOMPARE(m_program->appearance().scale(), 200);
    // A scale saved by an earlier version, above the new limit, opens at 200%.
    QSettings saved(m_folder->filePath(QStringLiteral("saved.ini")), QSettings::IniFormat);
    saved.setValue(QStringLiteral("general/scale"), 400);
    const Appearance appearance(saved);
    QCOMPARE(appearance.scale(), 200);
}

QTEST_MAIN(TestUiScaling)
#include "test_ui_scaling.moc"
