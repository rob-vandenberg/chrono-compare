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
#include "frame/session_store.h"
#include "frame/session_tab_bar.h"
#include "frame/session_view_registry.h"
#include "frame/window_manager.h"
#include "home/home_view.h"
#include "home/session_tree.h"
#include "home/session_type_buttons.h"
#include "version.h"

#include <QApplication>
#include <QDropEvent>
#include <QIcon>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QSplitter>
#include <QTemporaryDir>
#include <QToolBar>
#include <QTreeView>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_main_window.cpp 0.2.37

// --- Version history ----------------------------------------------------
// v0.2.37: The sessions are never narrower than 212 pixels
// v0.2.25: Media Compare is built
// v0.0.11: Hex Compare is built
// v0.0.10: The stand-in takes the place of the real Folder Compare
// v0.0.5: Tabs, windows, commands and the Home view
// v0.0.1: Initial release

using namespace chrono_compare;

namespace {

// A session type as a later file adds one.
class FakeFolderView : public SessionView
{
public:
    FakeFolderView(FrameServices& services, QWidget* parent)
        : SessionView(SessionType::FolderCompare, services, parent)
    {
    }

    CloseAnswer queryClose() override { return answer; }

    CloseAnswer answer = CloseAnswer::Close;
};

} // namespace

class TestMainWindow : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void the_window_opens_with_home_the_name_and_the_version();
    void the_program_has_its_icon_and_its_font();
    void a_command_that_is_not_built_is_shown_disabled();
    void starting_a_session_replaces_home_and_shows_its_title_and_toolbar();
    void a_tab_moves_to_a_new_window();
    void a_tab_that_must_first_save_closes_when_it_has();
    void a_tab_the_person_keeps_stays_open_on_exit();
    void closing_the_last_tab_returns_home_when_the_options_say_so();
    void dropped_folders_start_a_folder_compare();
    void the_search_finds_a_session_in_a_folder();
    void the_sessions_are_never_narrower_than_212_pixels();

private:
    QMenu* menu(const QString& caption) const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow* m_window = nullptr;
};

void TestMainWindow::initTestCase()
{
    setUpApplication();
    // In the place of the real one.
    const SessionViewRegistrar<FakeFolderView> registrar(SessionType::FolderCompare);
    QApplication::setQuitOnLastWindowClosed(false);
}

void TestMainWindow::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_manager = std::make_unique<WindowManager>(m_folder->filePath(QStringLiteral("settings.ini")));
    TabOptions options;
    options.warnWhenClosingMultipleTabs = false;
    options.warnWhenClosingMultipleWindows = false;
    m_manager->setTabOptions(options);
    m_window = m_manager->openWindow();
}

void TestMainWindow::cleanup()
{
    m_manager.reset();
}

QMenu* TestMainWindow::menu(const QString& caption) const
{
    for (QAction* action : m_window->menuBar()->actions()) {
        if (action->text().remove(QLatin1Char('&')) == caption) {
            return action->menu();
        }
    }
    return nullptr;
}

void TestMainWindow::the_window_opens_with_home_the_name_and_the_version()
{
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
    QCOMPARE(m_window->windowTitle(), QStringLiteral("Home - Chrono Compare ") + programVersion());
    QVERIFY(m_window->tabBar()->isHidden());
    QStringList menus;
    for (const QAction* action : m_window->menuBar()->actions()) {
        menus.append(action->text().remove(QLatin1Char('&')));
    }
    QCOMPARE(menus.join(QLatin1Char(' ')), QStringLiteral("Session View Tools Help"));
}

void TestMainWindow::the_program_has_its_icon_and_its_font()
{
    QVERIFY(!programIcon().pixmap(64).isNull());
    QCOMPARE(QFontInfo(QApplication::font()).family(), QStringLiteral("Noto Sans"));
}

void TestMainWindow::a_command_that_is_not_built_is_shown_disabled()
{
    QMenu* tools = menu(QStringLiteral("Tools"));
    QVERIFY(tools != nullptr);
    QVERIFY(!tools->actions().first()->isEnabled());
    m_manager->setProgramCommand(command_ids::options, [](MainWindow*) {});
    m_window->commandBars().updateStates();
    QVERIFY(tools->actions().first()->isEnabled());

    const auto* home = qobject_cast<HomeView*>(m_window->currentView());
    QVERIFY(home->typeButtons().button(SessionType::FolderCompare)->isEnabled());
    for (const SessionType type : {SessionType::TableCompare, SessionType::MediaCompare, SessionType::PictureCompare}) {
        QCOMPARE(home->typeButtons().button(type)->isEnabled(), SessionViewRegistry::instance().isAvailable(type));
    }
}

void TestMainWindow::starting_a_session_replaces_home_and_shows_its_title_and_toolbar()
{
    QVERIFY(m_window->commandBars().toolbar()->isHidden());
    const SessionRecord record{.type = SessionType::FolderCompare,
                               .paths = {QStringLiteral("/data/left"), QStringLiteral("/data/right")}};
    m_manager->openSession(record, SessionOrigin::Home, m_window->currentView());
    QCOMPARE(m_window->views().size(), 1);
    QCOMPARE(m_window->windowTitle(),
             QStringLiteral("left <--> right - Folder Compare - Chrono Compare ") + programVersion());
    QVERIFY(!m_window->commandBars().toolbar()->isHidden());

    m_window->commandBars().action(command_ids::newTab)->trigger();
    QCOMPARE(m_window->views().size(), 2);
    QVERIFY(!m_window->tabBar()->isHidden());
    QCOMPARE(m_window->currentView()->type(), SessionType::Home);

    m_window->closeView(m_window->views().first());
    QCOMPARE(m_manager->sessionStore().children(SessionStore::autoSavedRoot()).size(), 1);
}

void TestMainWindow::a_tab_moves_to_a_new_window()
{
    SessionView* view = m_manager->openSession({}, SessionOrigin::New, m_window->currentView());
    m_manager->moveView(view, nullptr);
    QCOMPARE(m_manager->windows().size(), 2);
    QCOMPARE(m_window->views().size(), 1);
    QCOMPARE(m_manager->windows().last()->currentView(), view);
    // Back again, and the emptied window goes.
    m_manager->moveView(view, m_window);
    QCOMPARE(m_manager->windows().size(), 1);
    QCOMPARE(m_window->currentView(), view);
}

void TestMainWindow::a_tab_that_must_first_save_closes_when_it_has()
{
    auto* view = dynamic_cast<FakeFolderView*>(m_manager->openSession({}, SessionOrigin::New, m_window->currentView()));
    view->answer = CloseAnswer::Later;
    m_window->closeView(view);
    QCOMPARE(m_window->views().size(), 2);
    emit view->closeDecided(true);
    QCOMPARE(m_window->views().size(), 1);
}

void TestMainWindow::a_tab_the_person_keeps_stays_open_on_exit()
{
    auto* view = dynamic_cast<FakeFolderView*>(m_manager->openSession({}, SessionOrigin::New, m_window->currentView()));
    view->answer = CloseAnswer::Stay;
    m_manager->openWindow();
    m_manager->exit();
    QCOMPARE(m_manager->windows().size(), 2);
    QCOMPARE(m_window->views().size(), 2);
    view->answer = CloseAnswer::Close;
    m_manager->exit();
    QVERIFY(m_manager->windows().isEmpty());
}

void TestMainWindow::closing_the_last_tab_returns_home_when_the_options_say_so()
{
    TabOptions options = m_manager->tabOptions();
    options.hideTabBarIfSingleTab = false;
    options.closingLastTabClosesWindow = false;
    m_manager->setTabOptions(options);
    QVERIFY(!m_window->tabBar()->isHidden());
    m_manager->openSession({}, SessionOrigin::Home, m_window->currentView());
    m_window->closeView(m_window->currentView());
    QCOMPARE(m_window->views().size(), 1);
    QCOMPARE(m_window->currentView()->type(), SessionType::Home);
}

void TestMainWindow::dropped_folders_start_a_folder_compare()
{
    QMimeData data;
    data.setUrls({QUrl::fromLocalFile(m_folder->path()), QUrl::fromLocalFile(QStringLiteral("/"))});
    QDragEnterEvent enter(QPoint(5, 5), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(m_window->currentView(), &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(QPointF(5, 5), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(m_window->currentView(), &drop);
    QTRY_COMPARE(m_window->currentView()->type(), SessionType::FolderCompare);
    QCOMPARE(m_window->currentView()->sessionRecord().paths.size(), 2);
}

void TestMainWindow::the_search_finds_a_session_in_a_folder()
{
    SessionStore& store = m_manager->sessionStore();
    const QString folder = store.addFolder(SessionStore::savedRoot(), QStringLiteral("Work"));
    store.addSession(folder, {.name = QStringLiteral("Deploy")});
    store.addSession(SessionStore::savedRoot(), {.name = QStringLiteral("Photos")});
    const auto* home = qobject_cast<HomeView*>(m_window->currentView());
    const QAbstractItemModel* model = home->tree().view()->model();
    QCOMPARE(model->rowCount(), 4);
    home->tree().searchEdit()->setText(QStringLiteral("depl"));
    QCOMPARE(model->rowCount(), 1);
    QCOMPARE(model->index(0, 0, model->index(0, 0)).data().toString(), QStringLiteral("Deploy"));
    home->tree().searchEdit()->clear();
    QCOMPARE(model->rowCount(), 4);
}

void TestMainWindow::the_sessions_are_never_narrower_than_212_pixels()
{
    m_window->resize(1089, 660);
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
    const auto* home = qobject_cast<HomeView*>(m_window->currentView());
    auto* splitter = home->findChild<QSplitter*>();
    QVERIFY(splitter != nullptr);
    splitter->setSizes({50, 1000});
    QCOMPARE(splitter->sizes().constFirst(), 212);
    QCOMPARE(home->tree().width(), 212);
}

QTEST_MAIN(TestMainWindow)
#include "test_main_window.moc"
