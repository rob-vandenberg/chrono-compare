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


#include "files/backup_options.h"
#include "sessions/child_session_settings.h"
#include "sessions/file_session_store.h"
#include "sessions/running_program.h"
#include "sessions/workspace_store.h"

#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <unistd.h>

// --- Version ------------------------------------------------------------
// test_sessions_on_disk.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

using namespace chrono_compare;

namespace {

SessionRecord folders(const QString& name, const QString& left = QStringLiteral("/data/left"))
{
    SessionRecord record;
    record.name = name;
    record.paths = {left, QStringLiteral("/data/right")};
    record.settings = {{QStringLiteral("filters"), QStringList{QStringLiteral("*.txt"), QStringLiteral("-tmp")}},
                       {QStringLiteral("tolerance"), 2}};
    return record;
}

} // namespace

class TestSessionsOnDisk : public QObject
{
    Q_OBJECT

private slots:
    void init() { m_folder = std::make_unique<QTemporaryDir>(); }
    void saved_sessions_are_there_at_the_next_start();
    void two_running_copies_keep_each_others_changes();
    void a_folder_another_copy_put_a_session_in_is_not_deleted_with_it();
    void a_locked_session_is_not_changed();
    void a_damaged_file_is_kept_aside();
    void a_file_of_a_newer_version_is_left_alone();
    void a_folder_that_cannot_be_written_to_is_told_and_nothing_is_lost();
    void the_oldest_auto_saved_sessions_go();
    void shared_sessions_are_read_only();
    void a_child_session_starts_with_what_its_parent_remembers();
    void workspaces_are_saved_renamed_and_removed();
    void a_second_start_hands_over_to_the_first();
    void the_backup_settings_are_remembered();

private:
    QString path(const QString& name) const { return m_folder->filePath(name); }
    QByteArray read(const QString& name) const;
    void write(const QString& name, const QByteArray& bytes) const;
    // A store that has read its file.
    std::unique_ptr<FileSessionStore> store() const;

    std::unique_ptr<QTemporaryDir> m_folder;
};

QByteArray TestSessionsOnDisk::read(const QString& name) const
{
    QFile file(path(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void TestSessionsOnDisk::write(const QString& name, const QByteArray& bytes) const
{
    QFile file(path(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
}

std::unique_ptr<FileSessionStore> TestSessionsOnDisk::store() const
{
    auto store = std::make_unique<FileSessionStore>(m_folder->path());
    QSignalSpy loaded(store.get(), &FileSessionStore::loaded);
    return loaded.wait() ? std::move(store) : nullptr;
}

void TestSessionsOnDisk::saved_sessions_are_there_at_the_next_start()
{
    {
        const auto first = store();
        const QString folder = first->addFolder(SessionStore::savedRoot(), QStringLiteral("Work"));
        first->addSession(folder, folders(QStringLiteral("Deploy")));
        SessionRecord defaults = folders(QString());
        defaults.type = SessionType::TextCompare;
        first->setDefaults(SessionType::TextCompare, defaults);
        first->addAutoSaved(folders(QString()));
    }
    const auto second = store();
    const QList<SessionNode> saved = second->children(SessionStore::savedRoot());
    QCOMPARE(saved.size(), 1);
    QCOMPARE(saved.first().name, QStringLiteral("Work"));
    const SessionRecord record = second->children(saved.first().id).first().record;
    QCOMPARE(record.name, QStringLiteral("Deploy"));
    QCOMPARE(record.paths, folders(QString()).paths);
    QCOMPARE(record.settings.value(QStringLiteral("filters")).toStringList().size(), 2);
    QCOMPARE(record.settings.value(QStringLiteral("tolerance")).toInt(), 2);
    QCOMPARE(second->children(SessionStore::autoSavedRoot()).size(), 1);
    QVERIFY(second->children(SessionStore::autoSavedRoot()).first().record.lastUsed.isValid());
    // Defaults hold the rules, not the files.
    QVERIFY(second->defaults(SessionType::TextCompare).paths.isEmpty());
    QVERIFY(!second->defaults(SessionType::TextCompare).settings.isEmpty());
}

void TestSessionsOnDisk::two_running_copies_keep_each_others_changes()
{
    const auto first = store();
    const auto second = store();
    first->addSession(SessionStore::savedRoot(), folders(QStringLiteral("One")));
    second->addSession(SessionStore::savedRoot(), folders(QStringLiteral("Two")));
    QTRY_COMPARE(first->children(SessionStore::savedRoot()).size(), 2);
    QTRY_COMPARE(second->children(SessionStore::savedRoot()).size(), 2);

    const QString one = first->children(SessionStore::savedRoot()).first().id;
    QVERIFY(first->rename(one, QStringLiteral("One again")));
    QVERIFY(second->remove(second->children(SessionStore::savedRoot()).last().id));
    QTRY_COMPARE(first->children(SessionStore::savedRoot()).size(), 1);
    QTRY_COMPARE(second->node(one).record.name, QStringLiteral("One again"));
}

void TestSessionsOnDisk::a_folder_another_copy_put_a_session_in_is_not_deleted_with_it()
{
    SavedSessions seen;
    seen.add(SessionStore::savedRoot(), {.id = QStringLiteral("f"), .isFolder = true, .name = QStringLiteral("Work"), .record = {}});
    seen.add(QStringLiteral("f"), {.id = QStringLiteral("a"), .record = folders(QStringLiteral("Old"))});
    const QStringList toRemove = seen.withDescendants(QStringLiteral("f"));
    SavedSessions onDisk = seen;
    onDisk.add(QStringLiteral("f"), {.id = QStringLiteral("b"), .record = folders(QStringLiteral("New"))});
    onDisk.remove(toRemove);
    QCOMPARE(onDisk.children(QStringLiteral("f")).size(), 1);
    QCOMPARE(onDisk.children(QStringLiteral("f")).first().record.name, QStringLiteral("New"));
}

void TestSessionsOnDisk::a_locked_session_is_not_changed()
{
    const auto sessions = store();
    const QString folder = sessions->addFolder(SessionStore::savedRoot(), QStringLiteral("Work"));
    const QString id = sessions->addSession(folder, folders(QStringLiteral("Deploy")));
    QVERIFY(sessions->setLocked(id, true));
    QVERIFY(!sessions->update(id, folders(QStringLiteral("Other"))));
    QVERIFY(!sessions->remove(id));
    QVERIFY(!sessions->remove(folder));
    QVERIFY(sessions->setLocked(id, false));
    QVERIFY(sessions->remove(folder));
}

void TestSessionsOnDisk::a_damaged_file_is_kept_aside()
{
    const QByteArray damaged = R"({"saved":[{"id":"a","name":"De)";
    write(QStringLiteral("sessions.json"), damaged);
    {
        const auto sessions = store();
        sessions->addSession(SessionStore::savedRoot(), folders(QStringLiteral("New")));
    }
    const QStringList kept = QDir(m_folder->path()).entryList({QStringLiteral("sessions.json.damaged-*")});
    QCOMPARE(kept.size(), 1);
    QCOMPARE(read(kept.first()), damaged);
    QCOMPARE(store()->children(SessionStore::savedRoot()).size(), 1);
}

void TestSessionsOnDisk::a_file_of_a_newer_version_is_left_alone()
{
    const QByteArray newer = R"({"version":99,"saved":[]})";
    write(QStringLiteral("sessions.json"), newer);
    {
        const auto sessions = store();
        const QSignalSpy problem(sessions.get(), &FileSessionStore::problemChanged);
        sessions->addSession(SessionStore::savedRoot(), folders(QStringLiteral("New")));
    }
    QCOMPARE(read(QStringLiteral("sessions.json")), newer);
}

void TestSessionsOnDisk::a_folder_that_cannot_be_written_to_is_told_and_nothing_is_lost()
{
    if (::geteuid() == 0) {
        QSKIP("root can write everywhere");
    }
    {
        const auto sessions = store();
        sessions->addSession(SessionStore::savedRoot(), folders(QStringLiteral("Old")));
    }
    const QByteArray before = read(QStringLiteral("sessions.json"));
    QVERIFY(QFile::setPermissions(m_folder->path(), QFile::ReadOwner | QFile::ExeOwner));
    {
        const auto sessions = store();
        QSignalSpy problem(sessions.get(), &FileSessionStore::problemChanged);
        sessions->addSession(SessionStore::savedRoot(), folders(QStringLiteral("New")));
        QVERIFY(problem.wait());
        // Still there for as long as the program runs.
        QCOMPARE(sessions->children(SessionStore::savedRoot()).size(), 2);
        QCOMPARE(read(QStringLiteral("sessions.json")), before);
        // Room again: written at the latest when the program ends.
        QVERIFY(QFile::setPermissions(m_folder->path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    }
    QCOMPARE(store()->children(SessionStore::savedRoot()).size(), 2);
}

void TestSessionsOnDisk::the_oldest_auto_saved_sessions_go()
{
    const auto sessions = store();
    sessions->setAutoSavedLimit(2);
    for (const char* left : {"/a", "/b", "/c", "/a"}) {
        sessions->addAutoSaved(folders(QString(), QString::fromLatin1(left)));
    }
    const QList<SessionNode> kept = sessions->children(SessionStore::autoSavedRoot());
    QCOMPARE(kept.size(), 2);
    QCOMPARE(kept.first().record.paths.first(), QStringLiteral("/a"));
    sessions->setAutoSavedLimit(0);
    sessions->addAutoSaved(folders(QString()));
    QVERIFY(sessions->children(SessionStore::autoSavedRoot()).isEmpty());
}

void TestSessionsOnDisk::shared_sessions_are_read_only()
{
    write(QStringLiteral("team.json"),
          R"({"saved":[{"id":"f","folder":"Team","children":[{"id":"s","type":"folder-compare","name":"Release"}]}]})");
    const auto sessions = store();
    QSignalSpy changed(sessions.get(), &SessionStore::changed);
    sessions->setSharedFile(path(QStringLiteral("team.json")));
    QTRY_COMPARE(sessions->children(SessionStore::sharedRoot()).size(), 1);
    const SessionNode team = sessions->children(SessionStore::sharedRoot()).first();
    const SessionNode release = sessions->children(team.id).first();
    QCOMPARE(release.record.name, QStringLiteral("Release"));
    QVERIFY(release.record.locked);
    QVERIFY(!sessions->update(release.id, folders(QStringLiteral("Mine"))));
    QVERIFY(!sessions->setLocked(release.id, false));
    QVERIFY(!sessions->remove(team.id));
    QVERIFY(sessions->addSession(team.id, folders(QStringLiteral("Mine"))).isEmpty());
}

void TestSessionsOnDisk::a_child_session_starts_with_what_its_parent_remembers()
{
    const QString size = QStringLiteral("size");
    const auto child = [&](const QString& file, const QVariantMap& settings = {}) {
        SessionRecord record;
        record.type = SessionType::TextCompare;
        record.paths = {QStringLiteral("/data/left/") + file, QStringLiteral("/data/right/") + file};
        record.settings = settings;
        return record;
    };
    SessionRecord parent = folders(QString());
    const SessionRecord defaults = child(QString(), {{size, 1}});
    const QString notes = QStringLiteral("notes.txt");
    QCOMPARE(withChildSettings(parent, child(notes), defaults).settings.value(size).toInt(), 1);
    rememberForAllFiles(parent, child(notes, {{size, 2}}));
    rememberForTheseFiles(parent, child(notes, {{size, 3}}));
    QCOMPARE(withChildSettings(parent, child(notes), defaults).settings.value(size).toInt(), 3);
    QCOMPARE(withChildSettings(parent, child(QStringLiteral("other.txt")), defaults).settings.value(size).toInt(), 2);
}

void TestSessionsOnDisk::workspaces_are_saved_renamed_and_removed()
{
    {
        WorkspaceStore workspaces(m_folder->path());
        Workspace workspace{.name = QStringLiteral("Day")};
        workspace.windows.append({.geometry = "geometry", .tabs = {folders(QString()), folders(QString())}, .currentTab = 1});
        workspaces.save(workspace);
        workspaces.setShortcut(QStringLiteral("Day"), QStringLiteral("Ctrl+1"));
        // Saved again at exit; the shortcut stays.
        workspaces.save(workspace);
        workspace.name = QStringLiteral("Other");
        workspaces.save(workspace);
        QVERIFY(!workspaces.rename(QStringLiteral("Day"), QStringLiteral("Other")));
        QVERIFY(workspaces.rename(QStringLiteral("Day"), QStringLiteral("Night")));
        workspaces.remove(QStringLiteral("Other"));
    }
    WorkspaceStore workspaces(m_folder->path());
    QSignalSpy loaded(&workspaces, &WorkspaceStore::loaded);
    QVERIFY(loaded.wait());
    QCOMPARE(workspaces.names(), QStringList{QStringLiteral("Night")});
    const Workspace workspace = workspaces.workspace(QStringLiteral("Night"));
    QCOMPARE(workspace.shortcut, QStringLiteral("Ctrl+1"));
    QCOMPARE(workspace.windows.first().geometry, QByteArray("geometry"));
    QCOMPARE(workspace.windows.first().tabs.size(), 2);
    QCOMPARE(workspace.windows.first().currentTab, 1);
}

void TestSessionsOnDisk::a_second_start_hands_over_to_the_first()
{
    const QString socket = path(QStringLiteral("program.socket"));
    ProgramStart received;
    {
        RunningProgram first(socket);
        QCOMPARE(first.begin({}), RunningProgram::Role::First);
        connect(&first, &RunningProgram::started, this, [&](const ProgramStart& start) { received = start; });
        const ProgramStart start{.arguments = {QStringLiteral("a file.txt"), QStringLiteral("b.txt")},
                                 .folder = QStringLiteral("/data"), .activationToken = "token"};
        // The second start is another program, so it waits on a thread of its own here.
        auto role = RunningProgram::Role::Alone;
        std::unique_ptr<QThread> thread(QThread::create([&] { role = RunningProgram(socket).begin(start); }));
        thread->start();
        QTRY_VERIFY(thread->isFinished());
        QCOMPARE(role, RunningProgram::Role::HandedOver);
        QTRY_COMPARE(received.arguments, start.arguments);
        QCOMPARE(received.folder, start.folder);
        QCOMPARE(received.activationToken, start.activationToken);
    }
    // After it ended, also when it left its socket behind.
    write(QStringLiteral("program.socket"), {});
    RunningProgram next(socket);
    QCOMPARE(next.begin({}), RunningProgram::Role::First);
}

void TestSessionsOnDisk::the_backup_settings_are_remembered()
{
    QSettings settings(path(QStringLiteral("settings.ini")), QSettings::IniFormat);
    BackupSettings backup;
    backup.beforeSave = true;
    backup.naming = BackupNaming::OwnFolder;
    backup.folder = QStringLiteral("/backups");
    saveBackupSettings(settings, backup);
    const BackupSettings loaded = loadBackupSettings(settings);
    QVERIFY(loaded.beforeSave && !loaded.beforeCopy);
    QCOMPARE(loaded.naming, BackupNaming::OwnFolder);
    QCOMPARE(loaded.folder, QStringLiteral("/backups"));
}

QTEST_GUILESS_MAIN(TestSessionsOnDisk)
#include "test_sessions_on_disk.moc"
