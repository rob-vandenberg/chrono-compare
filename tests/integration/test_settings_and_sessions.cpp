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
#include "frame/main_window.h"
#include "frame/session_view_registry.h"
#include "frame/window_manager.h"
#include "sessions/file_session_store.h"
#include "sessions/program.h"
#include "sessions/session_commands.h"
#include "sessions/session_settings_dialog.h"
#include "sessions/session_settings_tabs.h"
#include "sessions/startup_options.h"
#include "sessions/workspace_commands.h"
#include "sessions/workspace_store.h"
#include "settings/appearance.h"
#include "settings/section_commands.h"
#include "settings/section_shortcuts.h"
#include "settings/settings_section_registry.h"
#include "settings/settings_window.h"

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_settings_and_sessions.cpp 0.4.39

// --- Version history ----------------------------------------------------
// v0.4.39: Every x and + of Settings > Keyboard shortcuts stays in sight
// v0.3.38: Settings > Keyboard shortcuts
// v0.0.9: Initial release

using namespace chrono_compare;

namespace {

const QString toleranceKey = QStringLiteral("tolerance");

template <SessionType viewType>
class FakeView : public SessionView
{
public:
    FakeView(FrameServices& services, QWidget* parent)
        : SessionView(viewType, services, parent)
    {
    }
};

// One number, as a session type's tab.
class FakeTab : public SessionSettingsTab
{
public:
    QString caption() const override { return QStringLiteral("Comparison"); }
    void load(const SessionRecord& record) override { number.setValue(record.settings.value(toleranceKey).toInt()); }
    void store(SessionRecord& record) const override { record.settings.insert(toleranceKey, number.value()); }

    QSpinBox number{this};
};

SessionSettingsEditor* createEditor(QWidget* parent)
{
    return new SessionSettingsTabs({new FakeTab}, parent);
}

const SessionViewRegistrar<FakeView<SessionType::FolderCompare>> folderRegistrar(SessionType::FolderCompare,
                                                                                createEditor);
const SessionViewRegistrar<FakeView<SessionType::TextCompare>> textRegistrar(SessionType::TextCompare, createEditor);

SessionRecord record(SessionType type, const QString& name)
{
    SessionRecord record;
    record.type = type;
    record.paths = {QStringLiteral("/data/left/") + name, QStringLiteral("/data/right/") + name};
    return record;
}

// Answers the next message box.
void answerNext(QMessageBox::StandardButton answer)
{
    QTimer::singleShot(0, qApp, [answer] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        QVERIFY(box != nullptr);
        box->button(answer)->click();
    });
}

} // namespace

class TestSettingsAndSessions : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void the_theme_and_scale_are_seen_at_once_and_cancel_puts_them_back();
    void ok_keeps_the_settings_and_restore_defaults_shows_the_standard();
    void a_shortcut_is_taken_from_another_command_after_a_question();
    void a_command_holds_several_keys_and_x_takes_one_away();
    void the_rows_show_each_key_with_its_x_and_a_plus();
    void the_list_keeps_its_place_when_a_key_is_taken_away();
    void every_x_and_plus_stays_inside_the_visible_list_in_every_view();
    void the_box_that_catches_a_key_passes_over_what_is_no_shortcut_and_escape_cancels();
    void nothing_is_kept_before_ok_and_restore_defaults_brings_back_the_keys();
    void the_toolbars_page_never_undoes_the_keys_of_the_shortcuts_page();
    void a_session_is_saved_renamed_locked_and_asked_about_when_changed();
    void session_settings_hold_for_this_view_the_parent_or_the_defaults();
    void clearing_a_session_leaves_an_empty_one();
    void a_workspace_comes_back_with_its_windows_and_tabs();
    void the_workspace_saved_at_exit_is_loaded_at_start();
    void a_second_start_opens_a_tab();

private:
    void startProgram();
    MainWindow* window() const { return m_program->windows().windows().last(); }
    SessionView* open(SessionType type, const QString& name, SessionOrigin origin = SessionOrigin::New,
                      SessionView* requester = nullptr);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<Program> m_program;
};

void TestSettingsAndSessions::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

void TestSettingsAndSessions::startProgram()
{
    m_program = std::make_unique<Program>(m_folder->path(), m_folder->filePath(QStringLiteral("settings.ini")));
    TabOptions options;
    options.warnWhenClosingMultipleTabs = false;
    options.warnWhenClosingMultipleWindows = false;
    m_program->windows().setTabOptions(options);
    m_program->start({});
    QTRY_VERIFY(!m_program->windows().windows().isEmpty());
}

void TestSettingsAndSessions::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    startProgram();
}

void TestSettingsAndSessions::cleanup()
{
    if (m_program) {
        m_program->appearance().setScale(100);
    }
    m_program.reset();
}

SessionView* TestSettingsAndSessions::open(SessionType type, const QString& name, SessionOrigin origin,
                                           SessionView* requester)
{
    return m_program->windows().openSession(record(type, name), origin,
                                            requester == nullptr ? window()->currentView() : requester);
}

void TestSettingsAndSessions::the_theme_and_scale_are_seen_at_once_and_cancel_puts_them_back()
{
    Appearance& appearance = m_program->appearance();
    appearance.setTheme(Theme::Light);
    window()->commandBars().action(command_ids::options)->trigger();
    auto* settings = qobject_cast<SettingsWindow*>(QApplication::activeModalWidget());
    QVERIFY(settings != nullptr);
    const QFont font = QApplication::font();
    settings->section(QStringLiteral("general"))->findChild<QSlider*>()->setValue(150);
    QVERIFY(QApplication::font().pointSizeF() > font.pointSizeF() * 1.4);
    appearance.setTheme(Theme::Dark);
    QVERIFY(QApplication::palette().window().color().lightness() < 100);
    settings->reject();
    QCOMPARE(QApplication::font(), font);
    QCOMPARE(appearance.theme(), Theme::Light);
    QVERIFY(QApplication::palette().window().color().lightness() > 200);
}

void TestSettingsAndSessions::ok_keeps_the_settings_and_restore_defaults_shows_the_standard()
{
    SettingsWindow* settings = m_program->showSettings(window(), QStringLiteral("tweaks"));
    QCOMPARE(settings->currentSection(), QStringLiteral("tweaks"));
    auto* maximum = settings->section(QStringLiteral("tweaks"))->findChild<QSpinBox*>();
    maximum->setValue(1);
    settings->accept();
    open(SessionType::FolderCompare, QStringLiteral("a"));
    window()->closeView(window()->currentView());
    open(SessionType::FolderCompare, QStringLiteral("b"));
    window()->closeView(window()->currentView());
    QCOMPARE(m_program->sessions().children(SessionStore::autoSavedRoot()).size(), 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    settings = m_program->showSettings(window(), QStringLiteral("tweaks"));
    maximum = settings->section(QStringLiteral("tweaks"))->findChild<QSpinBox*>();
    QCOMPARE(maximum->value(), 1);
    settings->restoreDefaults();
    QCOMPARE(maximum->value(), 100);
    settings->reject();
}

void TestSettingsAndSessions::a_shortcut_is_taken_from_another_command_after_a_question()
{
    SettingsWindow* settings = m_program->showSettings(window(), settings_sections::shortcuts);
    auto* section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    bool answer = false;
    section->setReassignQuestion([&answer](const QString&, const Command& holder, const Command& taker) {
        return holder.id == command_ids::newTab && taker.id == command_ids::newWindow && answer;
    });
    // Ctrl+T is the key of New Tab.
    const QStringList before = section->keys(command_ids::newWindow);
    section->giveKey(command_ids::newWindow, QStringLiteral("Ctrl+T"));
    QCOMPARE(section->keys(command_ids::newWindow), before);
    QCOMPARE(section->keys(command_ids::newTab), QStringList{QStringLiteral("Ctrl+T")});
    answer = true;
    section->giveKey(command_ids::newWindow, QStringLiteral("Ctrl+T"));
    QCOMPARE(section->keys(command_ids::newWindow), before + QStringList{QStringLiteral("Ctrl+T")});
    QVERIFY(section->keys(command_ids::newTab).isEmpty());
    settings->accept();
    QVERIFY(window()->commandBars().action(command_ids::newWindow)->shortcuts().contains(
        QKeySequence(QStringLiteral("Ctrl+T"))));
    QVERIFY(window()->commandBars().action(command_ids::newTab)->shortcuts().isEmpty());
}

void TestSettingsAndSessions::a_command_holds_several_keys_and_x_takes_one_away()
{
    SettingsWindow* settings = m_program->showSettings(window(), settings_sections::shortcuts);
    auto* section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    for (const QString& key : section->keys(command_ids::newWindow)) {
        section->removeKey(command_ids::newWindow, key);
    }
    section->giveKey(command_ids::newWindow, QStringLiteral("Ctrl+Alt+F7"));
    section->giveKey(command_ids::newWindow, QStringLiteral("Ctrl+Alt+F8"));
    // The same key twice is one key.
    section->giveKey(command_ids::newWindow, QStringLiteral("Ctrl+Alt+F8"));
    QCOMPARE(section->keys(command_ids::newWindow),
             (QStringList{QStringLiteral("Ctrl+Alt+F7"), QStringLiteral("Ctrl+Alt+F8")}));
    settings->accept();
    QCOMPARE(window()->commandBars().action(command_ids::newWindow)->shortcuts(),
             (QList<QKeySequence>{QKeySequence(QStringLiteral("Ctrl+Alt+F7")),
                                  QKeySequence(QStringLiteral("Ctrl+Alt+F8"))}));

    settings = m_program->showSettings(window(), settings_sections::shortcuts);
    section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    // The x of the first key.
    auto* remove = section->list()->widget()->findChild<QToolButton*>(QStringLiteral("remove-%1-0").arg(command_ids::newWindow));
    QVERIFY(remove != nullptr);
    remove->click();
    QCOMPARE(section->keys(command_ids::newWindow), QStringList{QStringLiteral("Ctrl+Alt+F8")});
    settings->accept();
    QCOMPARE(window()->commandBars().action(command_ids::newWindow)->shortcuts(),
             QList<QKeySequence>{QKeySequence(QStringLiteral("Ctrl+Alt+F8"))});
}

void TestSettingsAndSessions::the_rows_show_each_key_with_its_x_and_a_plus()
{
    SettingsWindow* settings = m_program->showSettings(window(), settings_sections::shortcuts);
    auto* section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    for (const QString& key : section->keys(command_ids::newWindow)) {
        section->removeKey(command_ids::newWindow, key);
    }
    QWidget* rows = section->list()->widget();
    QVERIFY(rows->findChild<QLabel*>(QStringLiteral("no-key-") + command_ids::newWindow) != nullptr);
    QVERIFY(rows->findChild<QToolButton*>(QStringLiteral("add-") + command_ids::newWindow) != nullptr);
    QVERIFY(rows->findChild<QToolButton*>(QStringLiteral("remove-%1-0").arg(command_ids::newWindow)) == nullptr);
    section->giveKey(command_ids::newWindow, QStringLiteral("Ctrl+Alt+F7"));
    section->giveKey(command_ids::newWindow, QStringLiteral("Ctrl+Alt+F8"));
    rows = section->list()->widget();
    QVERIFY(rows->findChild<QLabel*>(QStringLiteral("no-key-") + command_ids::newWindow) == nullptr);
    const auto* second = rows->findChild<QLabel*>(QStringLiteral("key-%1-1").arg(command_ids::newWindow));
    QVERIFY(second != nullptr);
    QCOMPARE(second->text(), QKeySequence(QStringLiteral("Ctrl+Alt+F8")).toString(QKeySequence::NativeText));
    QVERIFY(rows->findChild<QToolButton*>(QStringLiteral("remove-%1-0").arg(command_ids::newWindow)) != nullptr);
    QVERIFY(rows->findChild<QToolButton*>(QStringLiteral("remove-%1-1").arg(command_ids::newWindow)) != nullptr);
    // In every view, every command stands under a heading with words.
    for (int view = 0; view < section->viewBox()->count(); ++view) {
        section->viewBox()->setCurrentIndex(view);
        for (const QLabel* label : section->list()->widget()->findChildren<QLabel*>()) {
            QVERIFY2(!label->text().isEmpty(), qPrintable(section->viewBox()->currentText()));
        }
    }
    settings->reject();
}

void TestSettingsAndSessions::the_list_keeps_its_place_when_a_key_is_taken_away()
{
    SettingsWindow* settings = m_program->showSettings(window(), settings_sections::shortcuts);
    auto* section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    settings->resize(800, 400);
    settings->show();
    QVERIFY(QTest::qWaitForWindowExposed(settings));
    QScrollBar* bar = section->list()->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 0);
    bar->setValue(bar->maximum());
    const int place = bar->value();
    section->removeKey(command_ids::newTab, QStringLiteral("Ctrl+T"));
    QCoreApplication::processEvents();
    QCOMPARE(bar->value(), place);
    settings->reject();
}

void TestSettingsAndSessions::every_x_and_plus_stays_inside_the_visible_list_in_every_view()
{
    SettingsWindow* settings = m_program->showSettings(window(), settings_sections::shortcuts);
    auto* section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    // The size the window opens with on the owner's desktop.
    settings->resize(800, 620);
    settings->show();
    QVERIFY(QTest::qWaitForWindowExposed(settings));
    QWidget* viewport = section->list()->viewport();
    for (int view = 0; view < section->viewBox()->count(); ++view) {
        section->viewBox()->setCurrentIndex(view);
        QWidget* rows = section->list()->widget();
        QTRY_VERIFY(rows->width() <= viewport->width());
        const QList<QToolButton*> buttons = rows->findChildren<QToolButton*>();
        QVERIFY(!buttons.isEmpty());
        for (const QToolButton* button : buttons) {
            const int left = button->mapTo(viewport, QPoint(0, 0)).x();
            QVERIFY2(left >= 0 && left + button->width() <= viewport->width(),
                     qPrintable(section->viewBox()->currentText() + QLatin1Char(' ') + button->objectName()));
        }
    }
    settings->reject();
}

void TestSettingsAndSessions::the_box_that_catches_a_key_passes_over_what_is_no_shortcut_and_escape_cancels()
{
    {
        CatchKeyDialog catching(QStringLiteral("New Window"), nullptr);
        catching.show();
        QTest::keyClick(&catching, Qt::Key_Shift, Qt::ShiftModifier);
        QTest::keyClick(&catching, Qt::Key_A);
        QVERIFY(catching.isVisible());
        QTest::keyClick(&catching, Qt::Key_Escape);
        QCOMPARE(catching.result(), static_cast<int>(QDialog::Rejected));
        QVERIFY(catching.key().isEmpty());
    }
    {
        CatchKeyDialog catching(QStringLiteral("New Window"), nullptr);
        catching.show();
        QTest::keyClick(&catching, Qt::Key_Tab, Qt::ControlModifier);
        QCOMPARE(catching.result(), static_cast<int>(QDialog::Accepted));
        QCOMPARE(catching.key(), QStringLiteral("Ctrl+Tab"));
    }
}

void TestSettingsAndSessions::nothing_is_kept_before_ok_and_restore_defaults_brings_back_the_keys()
{
    SettingsWindow* settings = m_program->showSettings(window(), settings_sections::shortcuts);
    auto* section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    section->removeKey(command_ids::newTab, QStringLiteral("Ctrl+T"));
    QVERIFY(section->keys(command_ids::newTab).isEmpty());
    settings->reject();
    QCOMPARE(window()->commandBars().action(command_ids::newTab)->shortcuts(),
             QList<QKeySequence>{QKeySequence(QStringLiteral("Ctrl+T"))});

    settings = m_program->showSettings(window(), settings_sections::shortcuts);
    section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    section->removeKey(command_ids::newTab, QStringLiteral("Ctrl+T"));
    settings->accept();
    QVERIFY(window()->commandBars().action(command_ids::newTab)->shortcuts().isEmpty());

    settings = m_program->showSettings(window(), settings_sections::shortcuts);
    section = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    section->showDefaults();
    QCOMPARE(section->keys(command_ids::newTab), QStringList{QStringLiteral("Ctrl+T")});
    settings->accept();
    QCOMPARE(window()->commandBars().action(command_ids::newTab)->shortcuts(),
             QList<QKeySequence>{QKeySequence(QStringLiteral("Ctrl+T"))});
}

void TestSettingsAndSessions::the_toolbars_page_never_undoes_the_keys_of_the_shortcuts_page()
{
    SettingsWindow* settings = m_program->showSettings(window(), settings_sections::shortcuts);
    auto* shortcuts = qobject_cast<ShortcutsSection*>(settings->section(settings_sections::shortcuts));
    auto* commands = qobject_cast<CommandsSection*>(settings->section(settings_sections::commands));
    shortcuts->removeKey(command_ids::newTab, QStringLiteral("Ctrl+T"));
    // Restore Defaults of the toolbars page leaves the keys alone.
    commands->showDefaults();
    settings->accept();
    QVERIFY(window()->commandBars().action(command_ids::newTab)->shortcuts().isEmpty());
}

void TestSettingsAndSessions::a_session_is_saved_renamed_locked_and_asked_about_when_changed()
{
    FileSessionStore& store = m_program->sessions();
    SessionView* view = open(SessionType::FolderCompare, QStringLiteral("a"));
    m_program->sessionCommands().saveIn(*view, SessionStore::savedRoot(), QStringLiteral("Deploy"), {});
    QCOMPARE(view->title(), QStringLiteral("Deploy"));
    const QString id = store.children(SessionStore::savedRoot()).first().id;
    store.rename(id, QStringLiteral("Release"));
    QCOMPARE(view->title(), QStringLiteral("Release"));

    SessionRecord changed = view->sessionRecord();
    changed.settings.insert(toleranceKey, 7);
    view->applyRecord(changed);
    answerNext(QMessageBox::Cancel);
    window()->closeView(view);
    QVERIFY(window()->views().contains(view));
    answerNext(QMessageBox::Save);
    window()->closeView(view);
    QVERIFY(!window()->views().contains(view));
    QCOMPARE(store.node(id).record.settings.value(toleranceKey).toInt(), 7);

    view = m_program->windows().openSession(store.node(id).record, SessionOrigin::New, window()->currentView());
    QAction* locked = window()->commandBars().action(command_ids::sessionLocked);
    locked->trigger();
    QVERIFY(store.node(id).record.locked);
    QVERIFY(locked->isChecked());
    QVERIFY(!window()->commandBars().action(command_ids::saveSession)->isEnabled());
}

void TestSettingsAndSessions::session_settings_hold_for_this_view_the_parent_or_the_defaults()
{
    SessionView* parent = open(SessionType::FolderCompare, QString());
    const auto set = [](SessionView* view, SettingsScope scope, int value) {
        SessionSettingsDialog dialog(*view);
        dialog.scopeBox()->setCurrentIndex(dialog.scopeBox()->findData(static_cast<int>(scope)));
        dialog.editor()->findChild<QSpinBox*>()->setValue(value);
        dialog.accept();
    };
    const auto tolerance = [](const SessionView* view) {
        return view->sessionRecord().settings.value(toleranceKey).toInt();
    };
    const auto child = [&](const QString& name) {
        return open(SessionType::TextCompare, name, SessionOrigin::Child, parent);
    };
    QCOMPARE(SessionSettingsDialog(*parent).scopeBox()->count(), 2);
    SessionView* notes = child(QStringLiteral("notes.txt"));
    QCOMPARE(SessionSettingsDialog(*notes).scopeBox()->count(), 4);
    set(notes, SettingsScope::ThisView, 1);
    QCOMPARE(tolerance(notes), 1);
    QCOMPARE(tolerance(child(QStringLiteral("notes.txt"))), 0);
    set(notes, SettingsScope::Defaults, 2);
    QCOMPARE(tolerance(child(QStringLiteral("notes.txt"))), 2);
    set(notes, SettingsScope::AllFiles, 3);
    set(notes, SettingsScope::TheseFiles, 4);
    QCOMPARE(tolerance(child(QStringLiteral("notes.txt"))), 4);
    QCOMPARE(tolerance(child(QStringLiteral("other.txt"))), 3);
}

void TestSettingsAndSessions::clearing_a_session_leaves_an_empty_one()
{
    open(SessionType::FolderCompare, QStringLiteral("a"));
    window()->commandBars().action(command_ids::clearSession)->trigger();
    QCOMPARE(window()->views().size(), 2);
    QCOMPARE(window()->currentView()->type(), SessionType::FolderCompare);
    QVERIFY(window()->currentView()->sessionRecord().paths.isEmpty());
}

void TestSettingsAndSessions::a_workspace_comes_back_with_its_windows_and_tabs()
{
    open(SessionType::FolderCompare, QStringLiteral("a"));
    m_program->windows().openWindow();
    m_program->workspaceCommands().save(QStringLiteral("Day"));
    m_program->windows().windows().first()->closeView(m_program->windows().windows().first()->currentView());
    m_program->workspaceCommands().load(QStringLiteral("Day"));
    QCOMPARE(m_program->windows().windows().size(), 2);
    const MainWindow* first = m_program->windows().windows().first();
    QCOMPARE(first->views().size(), 2);
    QCOMPARE(first->currentView()->sessionRecord().paths, record(SessionType::FolderCompare, QStringLiteral("a")).paths);
    m_program->workspaces().setShortcut(QStringLiteral("Day"), QStringLiteral("Ctrl+1"));
    QCOMPARE(first->actions().last()->shortcut(), QKeySequence(QStringLiteral("Ctrl+1")));
}

void TestSettingsAndSessions::the_workspace_saved_at_exit_is_loaded_at_start()
{
    StartupOptions options;
    options.loadWorkspace = QStringLiteral("Last");
    options.saveWorkspaceOnExit = QStringLiteral("Last");
    options.save(m_program->windows().settings());
    m_program->windows().openSession(record(SessionType::FolderCompare, QStringLiteral("a")), SessionOrigin::Home,
                                     window()->currentView());
    // The last tab, whose closing closes the program.
    window()->closeView(window()->currentView());
    QVERIFY(m_program->windows().windows().isEmpty());
    m_program.reset();
    startProgram();
    QCOMPARE(window()->views().size(), 1);
    QCOMPARE(window()->currentView()->type(), SessionType::FolderCompare);
}

void TestSettingsAndSessions::a_second_start_opens_a_tab()
{
    m_program->startAgain({});
    QCOMPARE(window()->views().size(), 2);
    m_program->startAgain({.arguments = {QStringLiteral("."), QStringLiteral("/")}, .folder = m_folder->path()});
    QTRY_COMPARE(window()->views().size(), 3);
    QCOMPARE(window()->currentView()->sessionRecord().paths, QStringList({m_folder->path(), QStringLiteral("/")}));
}

QTEST_MAIN(TestSettingsAndSessions)
#include "test_settings_and_sessions.moc"
