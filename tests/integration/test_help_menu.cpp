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
#include "frame/command_bars.h"
#include "frame/command_ids.h"
#include "frame/command_registry.h"
#include "frame/main_window.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "frame/window_manager.h"
#include "help/about_box.h"
#include "help/help_commands.h"
#include "sessions/file_session_store.h"
#include "sessions/program.h"
#include "settings/settings_section_registry.h"
#include "settings/settings_window.h"
#include "update/release_check.h"
#include "update/updater.h"

#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

// --- Version ------------------------------------------------------------
// test_help_menu.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the three commands of the Help menu

using namespace chrono_compare;

class TestHelpMenu : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void the_help_menu_holds_three_commands_in_order();
    void every_help_command_is_enabled_in_every_view();
    void keyboard_shortcuts_opens_the_settings_on_that_section();
    void open_the_support_page_asks_for_the_right_address_without_a_browser();
    void the_old_help_commands_are_gone();
    void the_settings_pages_list_the_new_commands();

private:
    MainWindow* window() const { return m_program->windows().windows().last(); }
    QMenu* helpMenu() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<Program> m_program;
};

void TestHelpMenu::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

void TestHelpMenu::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_program = std::make_unique<Program>(m_folder->path(), m_folder->filePath(QStringLiteral("settings.ini")));
    // Nothing goes to the network, and no browser opens.
    m_program->windows().settings().setValue(update_settings::frequency, static_cast<int>(CheckFrequency::Never));
    m_program->help().setUrlOpenerForTests([](const QUrl&) { return true; });
    m_program->start({});
    QTRY_VERIFY(!m_program->windows().windows().isEmpty());
}

void TestHelpMenu::cleanup()
{
    m_program.reset();
}

QMenu* TestHelpMenu::helpMenu() const
{
    for (QAction* action : window()->menuBar()->actions()) {
        if (action->text().remove(QLatin1Char('&')) == QStringLiteral("Help")) {
            return action->menu();
        }
    }
    return nullptr;
}

void TestHelpMenu::the_help_menu_holds_three_commands_in_order()
{
    QMenu* menu = helpMenu();
    QVERIFY(menu != nullptr);
    QStringList items;
    for (const QAction* action : menu->actions()) {
        QVERIFY(!action->isSeparator());
        items.append(action->text().remove(QLatin1Char('&')));
    }
    QCOMPARE(items, QStringList({"Open the support page", "Keyboard shortcuts...", "About..."}));
    QCOMPARE(window()->commandBars().action(command_ids::about)->shortcut(), QKeySequence(Qt::Key_F1));
}

void TestHelpMenu::every_help_command_is_enabled_in_every_view()
{
    QList<SessionType> types;
    for (const SessionType type : allSessionTypes()) {
        if (type == SessionType::Home || SessionViewRegistry::instance().isAvailable(type)) {
            types.append(type);
        }
    }
    QVERIFY(types.contains(SessionType::Home));
    for (const SessionType type : types) {
        if (type != SessionType::Home) {
            const SessionRecord record = m_program->sessions().defaults(type);
            QVERIFY2(m_program->windows().openSession(record, SessionOrigin::New, window()->currentView()) != nullptr,
                     qPrintable(sessionTypeId(type)));
        }
        QCOMPARE(window()->currentView()->type() == type || type == SessionType::Home, true);
        window()->commandBars().updateStates();
        for (const QString& id : {command_ids::supportPage, command_ids::keyboardShortcuts, command_ids::about}) {
            const std::optional<CommandState> state = window()->commandState(id);
            QVERIFY2(state.has_value() && state->enabled && state->visible,
                     qPrintable(sessionTypeId(type) + QLatin1Char(' ') + id));
            QVERIFY2(window()->commandBars().action(id)->isEnabled(), qPrintable(sessionTypeId(type) + QLatin1Char(' ') + id));
        }
    }
}

void TestHelpMenu::keyboard_shortcuts_opens_the_settings_on_that_section()
{
    window()->commandBars().action(command_ids::keyboardShortcuts)->trigger();
    auto* settings = qobject_cast<SettingsWindow*>(QApplication::activeModalWidget());
    QVERIFY(settings != nullptr);
    QCOMPARE(settings->currentSection(), settings_sections::shortcuts);
    settings->reject();
}

void TestHelpMenu::open_the_support_page_asks_for_the_right_address_without_a_browser()
{
    QList<QUrl> asked;
    m_program->help().setUrlOpenerForTests([&asked](const QUrl& address) {
        asked.append(address);
        return true;
    });
    window()->commandBars().action(command_ids::supportPage)->trigger();
    QCOMPARE(asked, QList<QUrl>({QUrl(QStringLiteral("https://github.com/rob-vandenberg/chrono-compare"))}));
    QCOMPARE(HelpCommands::supportPage(), asked.first());
    // Nothing else was opened by the other two.
    window()->commandBars().action(command_ids::about)->trigger();
    QCOMPARE(asked.size(), 1);
    m_program->help().aboutBox()->accept();
}

void TestHelpMenu::the_old_help_commands_are_gone()
{
    const QStringList old = {QStringLiteral("help.contents"), QStringLiteral("help.context"),
                             QStringLiteral("help.website"), QStringLiteral("help.check-for-updates"),
                             QStringLiteral("help.support")};
    for (const QString& id : old) {
        QVERIFY2(window()->commandBars().action(id) == nullptr, qPrintable(id));
    }
    // About keeps a command of its own, and the menu has nothing else.
    QCOMPARE(helpMenu()->actions().size(), 3);
}

void TestHelpMenu::the_settings_pages_list_the_new_commands()
{
    SettingsWindow* settings = m_program->showSettings(window(), settings_sections::shortcuts);
    QVERIFY(settings->section(settings_sections::shortcuts) != nullptr);
    settings->reject();
    settings = m_program->showSettings(window(), settings_sections::commands);
    QCOMPARE(settings->currentSection(), settings_sections::commands);
    settings->reject();
}

QTEST_MAIN(TestHelpMenu)
#include "test_help_menu.moc"
