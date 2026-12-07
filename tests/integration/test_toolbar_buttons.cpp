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

#include "frame/command_bars.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "sessions/program.h"
#include "settings/appearance.h"

#include <QApplication>
#include <QDir>
#include <QStyle>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>
#include <QtTest>

#include <algorithm>
#include <memory>

// --- Version ------------------------------------------------------------
// test_toolbar_buttons.cpp 0.1.22

// --- Version history ----------------------------------------------------
// v0.1.22: Initial release

using namespace chrono_compare;

class TestToolbarButtons : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void every_button_is_at_least_square_data();
    void every_button_is_at_least_square();
    void icons_alone_are_at_least_square();
    void a_wide_button_keeps_its_width();
    void other_buttons_stay_as_they_are();

private:
    QToolBar* toolbar() const;
    // Every button stands at the size it asks for, in the font in use.
    bool isLaidOut() const;
    void checkButtons() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<Program> m_program;
};

void TestToolbarButtons::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    const QDir folder(m_folder->path());
    QVERIFY(folder.mkpath(QStringLiteral("left")) && folder.mkpath(QStringLiteral("right")));
    m_program = std::make_unique<Program>(m_folder->filePath(QStringLiteral("settings")),
                                          m_folder->filePath(QStringLiteral("settings.ini")));
    m_program->start({.arguments = {folder.filePath(QStringLiteral("left")), folder.filePath(QStringLiteral("right"))},
                      .folder = m_folder->path()});
    QTRY_VERIFY(!m_program->windows().windows().isEmpty());
    m_program->windows().windows().first()->resize(2400, 500);
    QTRY_VERIFY(toolbar() != nullptr && toolbar()->findChildren<QToolButton*>().size() > 10);
}

void TestToolbarButtons::cleanup()
{
    m_program->appearance().setScale(100);
    m_program.reset();
    m_folder.reset();
}

QToolBar* TestToolbarButtons::toolbar() const
{
    return m_program->windows().windows().first()->findChild<QToolBar*>();
}

bool TestToolbarButtons::isLaidOut() const
{
    const QList<QToolButton*> buttons = toolbar()->findChildren<QToolButton*>(Qt::FindDirectChildrenOnly);
    return toolbar()->isVisible() && std::ranges::all_of(buttons, [](const QToolButton* button) {
        return !button->isVisible() || button->objectName() == QLatin1String("qt_toolbar_ext_button")
               || (button->font() == QApplication::font() && button->width() == button->sizeHint().width());
    });
}

void TestToolbarButtons::checkButtons() const
{
    int checked = 0;
    const QList<QToolButton*> buttons = toolbar()->findChildren<QToolButton*>(Qt::FindDirectChildrenOnly);
    for (const QToolButton* button : buttons) {
        if (!button->isVisible() || button->objectName() == QLatin1String("qt_toolbar_ext_button")) {
            continue;
        }
        const int arrow = button->popupMode() == QToolButton::MenuButtonPopup
                              ? button->style()->pixelMetric(QStyle::PM_MenuButtonIndicator, nullptr, button)
                              : 0;
        QVERIFY2(button->width() >= button->height() + arrow,
                 qPrintable(QStringLiteral("%1: %2 x %3, arrow %4")
                                .arg(button->text())
                                .arg(button->width())
                                .arg(button->height())
                                .arg(arrow)));
        ++checked;
    }
    QVERIFY(checked > 10);
}

void TestToolbarButtons::every_button_is_at_least_square_data()
{
    QTest::addColumn<int>("scale");
    QTest::newRow("100") << 100;
    QTest::newRow("150") << 150;
    QTest::newRow("75") << 75;
}

void TestToolbarButtons::every_button_is_at_least_square()
{
    QFETCH(int, scale);
    // While the program runs.
    m_program->appearance().setScale(scale);
    QTRY_VERIFY(isLaidOut());
    checkButtons();
}

void TestToolbarButtons::icons_alone_are_at_least_square()
{
    toolbar()->setToolButtonStyle(Qt::ToolButtonIconOnly);
    QTRY_VERIFY(isLaidOut());
    checkButtons();
    toolbar()->setToolButtonStyle(Qt::ToolButtonTextOnly);
    QTRY_VERIFY(isLaidOut());
    checkButtons();
}

void TestToolbarButtons::a_wide_button_keeps_its_width()
{
    QToolBar bar;
    auto* wide = new QToolButton;
    wide->setText(QStringLiteral("A text that is far wider than it is high"));
    bar.addWidget(wide);
    QToolButton alone;
    alone.setText(wide->text());
    QCOMPARE(wide->sizeHint().width(), alone.sizeHint().width());
}

void TestToolbarButtons::other_buttons_stay_as_they_are()
{
    QWidget window;
    auto* button = new QToolButton(&window);
    button->setText(QStringLiteral("i"));
    QVERIFY(button->sizeHint().width() < button->sizeHint().height());
}

QTEST_MAIN(TestToolbarButtons)
#include "test_toolbar_buttons.moc"
