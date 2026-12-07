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

#include "operations/item_transfer.h"
#include "operations/operation_builders.h"
#include "operations/operation_engine.h"
#include "operations/rename_mask.h"

#include <QDir>
#include <QDirIterator>
#include <QTemporaryDir>
#include <QtTest>

#include <csignal>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// test_operations.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

using namespace chrono_compare;
using namespace chrono_compare::operations;
using folders::Side;

namespace {

// Answers as told, and remembers what was asked.
class Person : public OperationListener
{
public:
    Answer ask(const Question& question) override
    {
        questions.append(question);
        return answer;
    }
    ErrorAnswer askAfterError(const FailedItem& item) override
    {
        errors.append(item.error.kind);
        if (repair)
            repair();
        return errorAnswer;
    }
    void progressed(const Progress& progress) override
    {
        if (onProgress)
            onProgress(progress);
    }

    Answer answer = Answer::Yes;
    ErrorAnswer errorAnswer = ErrorAnswer::Skip;
    std::function<void()> repair;
    std::function<void(const Progress&)> onProgress;
    QList<Question> questions;
    QList<FileErrorKind> errors;
};

// A disk that takes no more than so many bytes stands in for a full one.
class FullDisk
{
public:
    explicit FullDisk(rlim_t bytes)
    {
        ::getrlimit(RLIMIT_FSIZE, &m_previous);
        std::signal(SIGXFSZ, SIG_IGN);
        const rlimit small{bytes, m_previous.rlim_max};
        ::setrlimit(RLIMIT_FSIZE, &small);
    }
    ~FullDisk() { ::setrlimit(RLIMIT_FSIZE, &m_previous); }

private:
    rlimit m_previous;
};

} // namespace

class TestOperations : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void a_folder_is_copied_as_far_as_the_filter_lets_it();
    void a_newer_or_read_only_file_is_replaced_only_with_permission();
    void no_to_all_is_asked_once();
    void a_copy_backs_up_what_it_replaces();
    void a_folder_is_not_copied_into_itself();
    void links_are_copied_as_links_and_not_written_through();
    void a_cancelled_copy_keeps_the_old_file();
    void a_full_disk_is_reported_and_can_be_retried();
    void a_move_takes_everything_and_leaves_what_the_filter_hides();
    void a_move_to_another_disk_keeps_its_source_when_the_disk_is_full();
    void a_move_to_another_disk_removes_its_source_when_the_copy_is_there();
    void copy_to_folder_keeps_the_structure_asked_for();
    void a_folder_goes_to_the_trash_in_one_piece();
    void a_filtered_folder_is_deleted_without_what_is_hidden();
    void an_unreadable_folder_is_left_alone();
    void files_and_folders_are_exchanged();
    void an_exchange_that_fails_keeps_both();
    void files_are_renamed_into_each_others_names();
    void rename_masks_work_as_documented();
    void a_taken_name_is_not_overwritten();
    void timestamps_are_swapped_between_the_sides();
    void permissions_are_changed_and_mixed_ones_kept();
    void a_synchronization_copies_and_deletes();

private:
    QString place(const QString& name) const { return m_folder->filePath(name); }
    void write(const QString& name, const QByteArray& bytes = "x", qint64 seconds = 1'000'000'000) const;
    QByteArray bytes(const QString& name) const;
    QStringList tree(const QString& name) const;
    qint64 seconds(const QString& name) const;
    OperationItem item(const QString& path) const;
    OperationRequest request(const QList<Action>& actions) const;
    OperationResult run(const OperationRequest& request, std::stop_token stop = {});

    std::unique_ptr<QTemporaryDir> m_folder;
    Person m_person;
};

void TestOperations::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
    QVERIFY(QDir().mkpath(place("left")) && QDir().mkpath(place("right")) && QDir().mkpath(place("data")));
    m_person = {};
    // The trash of this test lies in its own folder.
    qputenv("XDG_DATA_HOME", place("data").toUtf8());
}

void TestOperations::cleanup()
{
    qunsetenv("XDG_DATA_HOME");
}

void TestOperations::write(const QString& name, const QByteArray& bytes, qint64 seconds) const
{
    const QString path = place(name);
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size());
    file.close();
    const timespec times[2] = {{seconds, 0}, {seconds, 0}};
    QCOMPARE(::utimensat(AT_FDCWD, qPrintable(path), times, 0), 0);
}

QByteArray TestOperations::bytes(const QString& name) const
{
    QFile file(place(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("missing");
}

QStringList TestOperations::tree(const QString& name) const
{
    QStringList result;
    QDirIterator iterator(place(name), QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                          QDirIterator::Subdirectories);
    while (iterator.hasNext())
        result.append(QDir(place(name)).relativeFilePath(iterator.next()));
    result.sort();
    return result;
}

qint64 TestOperations::seconds(const QString& name) const
{
    return QFileInfo(place(name)).lastModified().toSecsSinceEpoch();
}

OperationItem TestOperations::item(const QString& path) const
{
    return {place("left/" + path), place("right/" + path), path};
}

OperationRequest TestOperations::request(const QList<Action>& actions) const
{
    OperationRequest request;
    request.title = QStringLiteral("Test");
    request.actions = actions;
    return request;
}

OperationResult TestOperations::run(const OperationRequest& request, std::stop_token stop)
{
    return OperationEngine(request, m_person, stop).run();
}

void TestOperations::a_folder_is_copied_as_far_as_the_filter_lets_it()
{
    write("left/a/one.txt", "one");
    write("left/a/b/two.txt", "two");
    write("left/a/b/skip.o");
    QCOMPARE(::chmod(qPrintable(place("left/a/b")), 0500), 0);
    OperationRequest copy = request(actionsToSide(ActionKind::Copy, {item("a")}, Side::Left));
    copy.filter = [](const ContainedItem& item) { return !item.relativePath.endsWith(QLatin1String(".o")); };
    const OperationResult result = run(copy);
    QCOMPARE(tree("right"), (QStringList{"a", "a/b", "a/b/two.txt", "a/one.txt"}));
    QCOMPARE(bytes("right/a/b/two.txt"), QByteArray("two"));
    QCOMPARE(seconds("right/a/one.txt"), 1'000'000'000);
    QCOMPARE(QFileInfo(place("right/a/b")).permissions() & QFile::WriteOwner, QFile::Permissions());
    QCOMPARE(result.done, 2);
    QCOMPARE(result.bytes, 6);
    QVERIFY(m_person.questions.isEmpty() && m_person.errors.isEmpty());
    QFile::setPermissions(place("left/a/b"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QFile::setPermissions(place("right/a/b"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

void TestOperations::a_newer_or_read_only_file_is_replaced_only_with_permission()
{
    write("left/old.txt", "old");
    write("right/old.txt", "newer", 1'000'000'100);
    write("left/safe.txt", "unsafe");
    write("right/safe.txt", "safe");
    QCOMPARE(::chmod(qPrintable(place("right/safe.txt")), 0444), 0);
    write("left/plain.txt", "new", 1'000'000'100);
    write("right/plain.txt", "older");
    const OperationRequest copy =
        request(actionsToSide(ActionKind::Copy, {item("old.txt"), item("safe.txt"), item("plain.txt")}, Side::Left));
    m_person.answer = Answer::No;
    QCOMPARE(run(copy).skipped, 2);
    QCOMPARE(m_person.questions.size(), 2);
    QCOMPARE(m_person.questions.at(0).reasons, QuestionReasons(QuestionReason::Newer));
    QCOMPARE(m_person.questions.at(1).reasons, QuestionReasons(QuestionReason::ReadOnly));
    QCOMPARE(bytes("right/old.txt"), QByteArray("newer"));
    QCOMPARE(bytes("right/safe.txt"), QByteArray("safe"));
    QCOMPARE(bytes("right/plain.txt"), QByteArray("new"));

    m_person.answer = Answer::Yes;
    run(copy);
    QCOMPARE(bytes("right/old.txt"), QByteArray("old"));
    QCOMPARE(bytes("right/safe.txt"), QByteArray("unsafe"));
}

void TestOperations::no_to_all_is_asked_once()
{
    for (const QString& name : {QStringLiteral("a"), QStringLiteral("b")}) {
        write("left/" + name, "old");
        write("right/" + name, "newer", 1'000'000'100);
    }
    m_person.answer = Answer::NoToAll;
    QCOMPARE(run(request(actionsToSide(ActionKind::Copy, {item("a"), item("b")}, Side::Left))).skipped, 2);
    QCOMPARE(m_person.questions.size(), 1);
    QCOMPARE(bytes("right/b"), QByteArray("newer"));
}

void TestOperations::a_copy_backs_up_what_it_replaces()
{
    write("left/a.txt", "new", 1'000'000'100);
    write("right/a.txt", "old");
    OperationRequest copy = request(actionsToSide(ActionKind::Copy, {item("a.txt")}, Side::Left));
    copy.backup.beforeCopy = true;
    copy.backup.naming = BackupNaming::AppendBak;
    run(copy);
    QCOMPARE(bytes("right/a.txt"), QByteArray("new"));
    QCOMPARE(bytes("right/a.txt.bak"), QByteArray("old"));
}

void TestOperations::a_folder_is_not_copied_into_itself()
{
    write("left/a/one.txt");
    QVERIFY(QFile::link(place("left/a"), place("right/way")));
    const OperationResult result =
        run(request(actionsToFolder(ActionKind::Move, {item("a")}, Side::Left, place("right/way/deep"),
                                    FolderStructure::KeepBase)));
    QCOMPARE(result.failed, 1);
    QCOMPARE(tree("left"), (QStringList{"a", "a/one.txt"}));
}

void TestOperations::links_are_copied_as_links_and_not_written_through()
{
    write("left/real.txt", "real");
    QVERIFY(QFile::link(QStringLiteral("nowhere"), place("left/link")));
    write("right/kept.txt", "kept");
    QVERIFY(QFile::link(QStringLiteral("kept.txt"), place("right/real.txt")));
    m_person.answer = Answer::Yes;
    run(request(actionsToSide(ActionKind::Copy, {item("link"), item("real.txt")}, Side::Left)));
    QCOMPARE(QFileInfo(place("right/link")).readSymLink(), QStringLiteral("nowhere"));
    QCOMPARE(bytes("right/kept.txt"), QByteArray("kept"));
    QCOMPARE(bytes("right/real.txt"), QByteArray("real"));
    QVERIFY(!QFileInfo(place("right/real.txt")).isSymLink());
}

void TestOperations::a_cancelled_copy_keeps_the_old_file()
{
    write("left/big", QByteArray(3'000'000, 'n'), 1'000'000'100);
    write("right/big", "old");
    write("left/later", "later");
    std::stop_source stop;
    m_person.onProgress = [&](const Progress& progress) {
        if (progress.fileBytesDone > 0)
            stop.request_stop();
    };
    const OperationResult result = run(
        request(actionsToSide(ActionKind::Copy, {item("big"), item("later")}, Side::Left)), stop.get_token());
    QVERIFY(result.cancelled);
    QCOMPARE(result.done, 0);
    QCOMPARE(tree("right"), QStringList{"big"});
    QCOMPARE(bytes("right/big"), QByteArray("old"));
}

void TestOperations::a_full_disk_is_reported_and_can_be_retried()
{
    write("left/big", QByteArray(5000, 'n'), 1'000'000'100);
    write("right/big", "old");
    auto disk = std::make_unique<FullDisk>(1000);
    m_person.errorAnswer = ErrorAnswer::Retry;
    QByteArray whenFull;
    m_person.repair = [&] {
        whenFull = bytes("right/big");
        disk.reset();
    };
    const OperationResult result = run(request(actionsToSide(ActionKind::Copy, {item("big")}, Side::Left)));
    QCOMPARE(m_person.errors.size(), 1);
    QCOMPARE(whenFull, QByteArray("old"));
    QCOMPARE(result.failed, 0);
    QCOMPARE(bytes("right/big").size(), 5000);
    QCOMPARE(tree("right"), QStringList{"big"});
}

void TestOperations::a_move_takes_everything_and_leaves_what_the_filter_hides()
{
    write("left/a/one.txt", "one");
    write("left/a/hidden.o");
    write("left/a/b/two.txt", "two");
    QVERIFY(QFile::link(QStringLiteral("one.txt"), place("left/a/link")));
    OperationRequest move = request(actionsToSide(ActionKind::Move, {item("a")}, Side::Left));
    move.filter = [](const ContainedItem& item) { return !item.relativePath.endsWith(QLatin1String(".o")); };
    const OperationResult result = run(move);
    QCOMPARE(result.failed, 0);
    QCOMPARE(tree("left"), (QStringList{"a", "a/hidden.o"}));
    QCOMPARE(tree("right"), (QStringList{"a", "a/b", "a/b/two.txt", "a/link", "a/one.txt"}));
    QCOMPARE(bytes("right/a/one.txt"), QByteArray("one"));
}

void TestOperations::a_move_to_another_disk_keeps_its_source_when_the_disk_is_full()
{
    write("left/big", QByteArray(5000, 'n'));
    write("right/big", "old");
    TransferOptions options;
    options.overwrite = true;
    {
        const FullDisk disk(1000);
        QVERIFY(!moveByCopying(place("left/big"), place("right/big"), options, {}, {}).ok());
    }
    QCOMPARE(bytes("left/big").size(), 5000);
    QCOMPARE(bytes("right/big"), QByteArray("old"));
    QCOMPARE(tree("right"), QStringList{"big"});

    std::stop_source stop;
    const FileError cancelled = moveByCopying(place("left/big"), place("right/big"), options, stop.get_token(),
                                              [&](qint64, qint64) { stop.request_stop(); });
    QCOMPARE(cancelled.kind, FileErrorKind::Cancelled);
    QCOMPARE(bytes("left/big").size(), 5000);
    QCOMPARE(tree("right"), QStringList{"big"});
}

void TestOperations::a_move_to_another_disk_removes_its_source_when_the_copy_is_there()
{
    write("left/big", QByteArray(5000, 'n'));
    QVERIFY(QFile::link(QStringLiteral("somewhere"), place("left/link")));
    QVERIFY(moveByCopying(place("left/big"), place("right/big"), {}, {}, {}).ok());
    QVERIFY(moveByCopying(place("left/link"), place("right/link"), {}, {}, {}).ok());
    QCOMPARE(tree("left"), QStringList());
    QCOMPARE(bytes("right/big").size(), 5000);
    QCOMPARE(QFileInfo(place("right/link")).readSymLink(), QStringLiteral("somewhere"));
}

void TestOperations::copy_to_folder_keeps_the_structure_asked_for()
{
    const QStringList selected{"A/B/C/D/E/10.txt", "A/B/C/P/Q", "A/B/C/30.txt"};
    QCOMPARE(structuredPaths(selected, FolderStructure::KeepRelative),
             (QStringList{"D/E/10.txt", "P/Q", "30.txt"}));
    QCOMPARE(structuredPaths(selected, FolderStructure::KeepBase), selected);
    QCOMPARE(structuredPaths(selected, FolderStructure::DoNotKeep), (QStringList{"10.txt", "Q", "30.txt"}));

    write("left/A/B/30.txt", "30");
    write("left/A/Q/20.txt", "20");
    write("right/out/30.txt", "other");
    m_person.answer = Answer::No;
    run(request(actionsToFolder(ActionKind::Copy, {item("A/B/30.txt"), item("A/Q")}, Side::Left, place("right/out"),
                                FolderStructure::DoNotKeep)));
    QCOMPARE(m_person.questions.size(), 1);
    QCOMPARE(tree("right"), (QStringList{"out", "out/30.txt", "out/Q", "out/Q/20.txt"}));
    QCOMPARE(bytes("right/out/30.txt"), QByteArray("other"));
}

void TestOperations::a_folder_goes_to_the_trash_in_one_piece()
{
    write("left/a/b/one.txt", "one");
    const OperationResult result = run(request(deleteActions({item("a")}, true, false)));
    QCOMPARE(result.failed, 0);
    QCOMPARE(tree("left"), QStringList());
    QCOMPARE(bytes("data/Trash/files/a/b/one.txt"), QByteArray("one"));
}

void TestOperations::a_filtered_folder_is_deleted_without_what_is_hidden()
{
    write("left/a/one.txt");
    write("left/a/hidden.o");
    write("left/a/b/safe.txt");
    QCOMPARE(::chmod(qPrintable(place("left/a/b/safe.txt")), 0444), 0);
    write("left/a/c/two.txt");
    OperationRequest deletion = request(deleteActions({item("a")}, true, true));
    deletion.actions.removeLast(); // the right side has none
    deletion.useTrash = false;
    deletion.filter = [](const ContainedItem& item) { return !item.relativePath.endsWith(QLatin1String(".o")); };
    m_person.answer = Answer::No; // to deleting the read-only one
    const OperationResult result = run(deletion);
    QCOMPARE(m_person.questions.size(), 1);
    QCOMPARE(result.failed, 0);
    QCOMPARE(tree("left"), (QStringList{"a", "a/b", "a/b/safe.txt", "a/hidden.o"}));
}

void TestOperations::an_unreadable_folder_is_left_alone()
{
    if (::geteuid() == 0)
        QSKIP("the superuser can read everything");
    write("left/a/locked/one.txt");
    write("left/a/two.txt");
    QCOMPARE(::chmod(qPrintable(place("left/a/locked")), 0), 0);
    const OperationResult result = run(request(actionsToSide(ActionKind::Move, {item("a")}, Side::Left)));
    ::chmod(qPrintable(place("left/a/locked")), 0700);
    QCOMPARE(m_person.errors.value(0), FileErrorKind::PermissionDenied);
    QVERIFY(result.failed >= 1);
    QVERIFY(QFile::exists(place("left/a/locked/one.txt")));
    QVERIFY(QFile::exists(place("right/a/two.txt")));
}

void TestOperations::files_and_folders_are_exchanged()
{
    write("left/a/both", "L");
    write("right/a/both", "R");
    write("left/a/onlyleft", "l");
    write("right/a/sub/onlyright", "r");
    const OperationResult result = run(request(exchangeActions({item("a")})));
    QCOMPARE(result.failed, 0);
    QCOMPARE(bytes("left/a/both"), QByteArray("R"));
    QCOMPARE(bytes("right/a/both"), QByteArray("L"));
    QCOMPARE(tree("left"), (QStringList{"a", "a/both", "a/sub", "a/sub/onlyright"}));
    QCOMPARE(tree("right"), (QStringList{"a", "a/both", "a/onlyleft"}));
}

void TestOperations::an_exchange_that_fails_keeps_both()
{
    write("left/a", "small");
    write("right/a", QByteArray(5000, 'r'));
    {
        const FullDisk disk(1000);
        QVERIFY(!exchangeByCopying(place("left/a"), place("right/a"), {}, {}).ok());
    }
    QCOMPARE(bytes("left/a"), QByteArray("small"));
    QCOMPARE(bytes("right/a").size(), 5000);
    QCOMPARE(tree("left") + tree("right"), (QStringList{"a", "a"}));
    QVERIFY(exchangeByCopying(place("left/a"), place("right/a"), {}, {}).ok());
    QCOMPARE(bytes("right/a"), QByteArray("small"));
    QCOMPARE(bytes("left/a").size(), 5000);
    QCOMPARE(tree("left") + tree("right"), (QStringList{"a", "a"}));
}

void TestOperations::files_are_renamed_into_each_others_names()
{
    write("left/1", "one");
    write("left/2", "two");
    write("left/3", "three");
    // 1 and 2 swap, 3 becomes 4.
    const OperationResult result =
        run(request(renameActions({place("left/1"), place("left/2"), place("left/3")}, {"2", "1", "4"})));
    QCOMPARE(result.failed, 0);
    QCOMPARE(result.done, 3);
    QCOMPARE(tree("left"), (QStringList{"1", "2", "4"}));
    QCOMPARE(bytes("left/1"), QByteArray("two"));
    QCOMPARE(bytes("left/2"), QByteArray("one"));
}

void TestOperations::rename_masks_work_as_documented()
{
    const QStringList names{"abc1.txt", "abc2.txt", "abc3.txt"};
    QCOMPARE(overlapMask(names), QStringLiteral("abc?.txt"));
    QCOMPARE(namesFromMask(names, "abc?.bak"), (QStringList{"abc1.bak", "abc2.bak", "abc3.bak"}));
    QCOMPARE(namesFromMask(names, "a longer ?.txt").at(2), QStringLiteral("a longer 3.txt"));
    QCOMPARE(namesFromMask({"README", "NOTES"}, "*.*"), (QStringList{"README", "NOTES"}));
    QCOMPARE(namesFromMask(names, "*.bak").at(0), QStringLiteral("abc1.bak"));
    const QStringList photos{"trip 9.jpg", "trip 10.jpeg"};
    QCOMPARE(overlapMask(photos), QStringLiteral("trip *.jp*"));
    QCOMPARE(namesFromMask(photos, "Rome *.jp*"), (QStringList{"Rome 9.jpg", "Rome 10.jpeg"}));
    QCOMPARE(overlapMask({"one.txt"}), QStringLiteral("one.txt"));

    QCOMPARE(namesFromExpression(names, "txt", "bak"), QStringList({"abc1.bak", "abc2.bak", "abc3.bak"}));
    QCOMPARE(namesFromExpression(names, ".*(\\d\\.txt)", "xyz$1"),
             QStringList({"xyz1.txt", "xyz2.txt", "xyz3.txt"}));
    QString error;
    QVERIFY(!namesFromExpression(names, "(", "x", &error) && !error.isEmpty());
}

void TestOperations::a_taken_name_is_not_overwritten()
{
    write("left/a", "a");
    write("left/b", "b");
    QCOMPARE(run(request(renameActions({place("left/a")}, {"b"}))).failed, 1);
    QCOMPARE(m_person.errors, QList{FileErrorKind::AlreadyExists});
    QCOMPARE(bytes("left/b"), QByteArray("b"));
    QCOMPARE(run(request(newFolderActions({place("left/b")}))).failed, 1);
    QCOMPARE(run(request(newFolderActions({place("left/c")}))).failed, 0);
    QVERIFY(QFileInfo(place("left/c")).isDir());
}

void TestOperations::timestamps_are_swapped_between_the_sides()
{
    write("left/a", "l", 1'000'000'000);
    write("right/a", "r", 1'100'000'000);
    run(request(touchActions({item("a")}, std::nullopt)));
    QCOMPARE(seconds("left/a"), 1'100'000'000);
    QCOMPARE(seconds("right/a"), 1'000'000'000);
    run(request(touchActions({item("a")}, QDateTime::fromSecsSinceEpoch(1'200'000'000))));
    QCOMPARE(seconds("left/a"), 1'200'000'000);
    QCOMPARE(seconds("right/a"), 1'200'000'000);
}

void TestOperations::permissions_are_changed_and_mixed_ones_kept()
{
    write("left/a");
    write("right/a");
    ::chmod(qPrintable(place("left/a")), 0644);
    ::chmod(qPrintable(place("right/a")), 0750);
    run(request(permissionActions({item("a")}, 0020, 0007)));
    struct stat status;
    ::stat(qPrintable(place("left/a")), &status);
    QCOMPARE(status.st_mode & 0777, mode_t(0660));
    ::stat(qPrintable(place("right/a")), &status);
    QCOMPARE(status.st_mode & 0777, mode_t(0770));
}

void TestOperations::a_synchronization_copies_and_deletes()
{
    write("left/new.txt", "new");
    write("right/orphan.txt");
    write("left/changed.txt", "left");
    write("right/changed.txt", "right, newer", 1'000'000'100);
    OperationRequest synchronization =
        request(synchronizeActions({{item("new.txt"), SynchronizeAction::CopyToRight},
                                    {item("orphan.txt"), SynchronizeAction::DeleteRight},
                                    {item("changed.txt"), SynchronizeAction::CopyToRight}}));
    synchronization.isSynchronization = true;
    synchronization.settings.synchronize = SynchronizeConfirmations::NoToAll;
    run(synchronization);
    QVERIFY(m_person.questions.isEmpty());
    QCOMPARE(tree("right"), (QStringList{"changed.txt", "new.txt"}));
    QCOMPARE(bytes("right/changed.txt"), QByteArray("right, newer"));
}

QTEST_GUILESS_MAIN(TestOperations)
#include "test_operations.moc"
