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

#include "frame/command_settings.h"
#include "frame/dropped_paths.h"
#include "frame/memory_session_store.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_frame_core.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

using namespace chrono_compare;

class TestFrameCore : public QObject
{
    Q_OBJECT

private slots:
    void a_changed_shortcut_and_hidden_command_are_remembered();
    void picking_a_display_filter_layout_changes_the_toolbar();
    void a_folder_is_never_moved_into_itself_and_a_locked_session_stays();
    void closing_the_same_comparison_twice_keeps_it_once();
    void dropped_files_and_folders_give_the_fitting_session();

private:
    static CommandRegistry registry();
};

CommandRegistry TestFrameCore::registry()
{
    CommandRegistry registry;
    registry.addTable({
        {.id = QStringLiteral("copy"),
         .caption = "&Copy",
         .menuPath = {menus::edit},
         .menuPosition = 100,
         .toolbarPosition = 100,
         .onToolbar = true,
         .shortcuts = {QStringLiteral("Ctrl+C")}},
        {.id = QStringLiteral("cut"),
         .caption = "Cu&t",
         .menuPath = {menus::edit},
         .menuPosition = 110,
         .shortcuts = {QStringLiteral("Ctrl+X")}},
        {.id = QStringLiteral("show-orphans"),
         .caption = "Show Orphans",
         .menuPath = {menus::view},
         .toolbarPosition = 200,
         .displayFilterModes = {DisplayFilterMode::Favorites}},
    });
    return registry;
}

void TestFrameCore::a_changed_shortcut_and_hidden_command_are_remembered()
{
    const QTemporaryDir folder;
    const QString file = folder.filePath(QStringLiteral("settings.ini"));
    const CommandRegistry commands = registry();
    const SessionType type = SessionType::TextCompare;
    const Command& copy = *commands.find(type, QStringLiteral("copy"));
    const Command& cut = *commands.find(type, QStringLiteral("cut"));
    {
        CommandSettings settings(commands, std::make_unique<QSettings>(file, QSettings::IniFormat));
        QCOMPARE(settings.commandWithShortcut(type, QStringLiteral("Ctrl+X")), &cut);
        settings.reassignShortcut(type, copy, QStringLiteral("Ctrl+X"));
        settings.setOnToolbar(type, copy, false);
    }
    CommandSettings settings(commands, std::make_unique<QSettings>(file, QSettings::IniFormat));
    QCOMPARE(settings.shortcuts(type, copy), QStringList({QStringLiteral("Ctrl+C"), QStringLiteral("Ctrl+X")}));
    QVERIFY(settings.shortcuts(type, cut).isEmpty());
    QVERIFY(!settings.isOnToolbar(type, copy));
    QVERIFY(settings.isInMenu(type, copy));
    // Another view is not touched.
    QVERIFY(settings.isOnToolbar(SessionType::FolderCompare, copy));
    settings.resetShortcuts(type, cut);
    QCOMPARE(settings.shortcuts(type, cut), cut.shortcuts);
}

void TestFrameCore::picking_a_display_filter_layout_changes_the_toolbar()
{
    const QTemporaryDir folder;
    const CommandRegistry commands = registry();
    CommandSettings settings(
        commands, std::make_unique<QSettings>(folder.filePath(QStringLiteral("settings.ini")), QSettings::IniFormat));
    const SessionType type = SessionType::FolderCompare;
    const Command& orphans = *commands.find(type, QStringLiteral("show-orphans"));
    QVERIFY(!settings.isOnToolbar(type, orphans));
    settings.setDisplayFilterMode(type, DisplayFilterMode::Favorites);
    QVERIFY(settings.isOnToolbar(type, orphans));
    settings.setOnToolbar(type, orphans, false);
    QVERIFY(settings.hasCustomDisplayFilters(type));
}

void TestFrameCore::a_folder_is_never_moved_into_itself_and_a_locked_session_stays()
{
    MemorySessionStore store;
    const QString outer = store.addFolder(SessionStore::savedRoot(), QStringLiteral("Work"));
    const QString inner = store.addFolder(outer, QStringLiteral("Website"));
    const QString session = store.addSession(inner, {.name = QStringLiteral("Deploy")});
    QVERIFY(!store.move(outer, inner));
    QVERIFY(store.setLocked(session, true));
    QVERIFY(!store.remove(session));
    QVERIFY(!store.rename(session, QStringLiteral("Other")));
    QCOMPARE(store.node(session).record.name, QStringLiteral("Deploy"));
    QVERIFY(store.move(session, SessionStore::savedRoot()));
    QCOMPARE(store.children(SessionStore::savedRoot()).size(), 2);
}

void TestFrameCore::closing_the_same_comparison_twice_keeps_it_once()
{
    MemorySessionStore store;
    const SessionRecord first{.paths = {QStringLiteral("/a"), QStringLiteral("/b")}};
    store.addAutoSaved(first);
    store.addAutoSaved({.paths = {QStringLiteral("/a"), QStringLiteral("/c")}});
    store.addAutoSaved(first);
    const QList<SessionNode> kept = store.children(SessionStore::autoSavedRoot());
    QCOMPARE(kept.size(), 2);
    QCOMPARE(kept.first().record.paths, first.paths);
}

void TestFrameCore::dropped_files_and_folders_give_the_fitting_session()
{
    const QTemporaryDir folder;
    const QString left = folder.filePath(QStringLiteral("left"));
    const QString right = folder.filePath(QStringLiteral("right"));
    QVERIFY(QDir().mkpath(left) && QDir().mkpath(right));
    const QString file = folder.filePath(QStringLiteral("notes.txt"));

    QCOMPARE(sessionForPaths({left, right}, {}).type, SessionType::FolderCompare);
    QCOMPARE(sessionForPaths({file, file}, {}).type, SessionType::TextCompare);
    QCOMPARE(sessionForPaths({file, file, file}, {}).type, SessionType::TextMerge);
    QCOMPARE(sessionForPaths({folder.filePath(QStringLiteral("fix.patch"))}, {}).type, SessionType::TextPatch);
    QCOMPARE(sessionForPaths({file, left}, {}).paths.last(), left + QStringLiteral("/notes.txt"));
}

QTEST_GUILESS_MAIN(TestFrameCore)
#include "test_frame_core.moc"
