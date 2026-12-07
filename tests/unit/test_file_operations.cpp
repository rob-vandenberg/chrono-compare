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

#include "files/file_copy.h"
#include "files/file_removal.h"

#include <QDateTime>
#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

#include <csignal>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// test_file_operations.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

using namespace chrono_compare;

class TestFileOperations : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void a_copy_keeps_content_timestamp_and_permissions();
    void a_cancelled_copy_leaves_no_half_file();
    void a_failed_copy_leaves_the_old_target_whole();
    void an_existing_target_is_kept_when_not_to_be_overwritten();
    void a_file_is_not_copied_onto_itself();
    void a_symbolic_link_is_copied_as_a_link_when_asked();
    void the_backup_is_named_as_chosen();
    void a_copy_backs_up_the_file_it_overwrites();
    void a_file_goes_to_the_trash_and_is_deleted_for_good();

private:
    QString place(const QString& name) const { return m_folder->filePath(name); }
    QString write(const QString& name, const QByteArray& bytes) const;
    static QByteArray bytesOf(const QString& path);
    QStringList names() const { return QDir(m_folder->path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot); }

    std::unique_ptr<QTemporaryDir> m_folder;
};

void TestFileOperations::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
}

QString TestFileOperations::write(const QString& name, const QByteArray& bytes) const
{
    QFile file(place(name));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? place(name) : QString();
}

QByteArray TestFileOperations::bytesOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("unreadable");
}

void TestFileOperations::a_copy_keeps_content_timestamp_and_permissions()
{
    const QByteArray bytes = QByteArray("0123456789").repeated(250'000);
    const QString source = write("source", bytes);
    QCOMPARE(::chmod(qPrintable(source), 0750), 0);
    const timespec times[2] = {{1'000'000'000, 5}, {1'000'000'000, 123'456'789}};
    QCOMPARE(::utimensat(AT_FDCWD, qPrintable(source), times, 0), 0);

    qint64 lastDone = 0;
    const FileError error = copyFile(source, place("target"), {}, {}, [&](qint64 done, qint64 total) {
        QVERIFY(done > lastDone && total == bytes.size());
        lastDone = done;
    });
    QVERIFY2(error.ok(), qPrintable(error.reason));
    QCOMPARE(lastDone, bytes.size());
    QVERIFY(bytesOf(place("target")) == bytes);
    struct stat status;
    QCOMPARE(::stat(qPrintable(place("target")), &status), 0);
    QCOMPARE(status.st_mode & 0777, mode_t(0750));
    QCOMPARE(status.st_mtim.tv_sec, 1'000'000'000);
    QCOMPARE(status.st_mtim.tv_nsec, 123'456'789);
}

void TestFileOperations::a_cancelled_copy_leaves_no_half_file()
{
    const QString source = write("source", QByteArray(3'000'000, 'x'));
    std::stop_source stop;
    const FileError error = copyFile(source, place("target"), {}, stop.get_token(),
                                     [&](qint64, qint64) { stop.request_stop(); });
    QCOMPARE(error.kind, FileErrorKind::Cancelled);
    QCOMPARE(names(), QStringList{"source"});
}

void TestFileOperations::a_failed_copy_leaves_the_old_target_whole()
{
    // A limit on the size of files stands in for a full disk: the write fails halfway.
    const QString source = write("source", QByteArray(5000, 'x'));
    const QString target = write("target", "old");
    rlimit previous;
    QCOMPARE(::getrlimit(RLIMIT_FSIZE, &previous), 0);
    std::signal(SIGXFSZ, SIG_IGN);
    const rlimit small{1000, previous.rlim_max};
    QCOMPARE(::setrlimit(RLIMIT_FSIZE, &small), 0);
    const FileError error = copyFile(source, target, {});
    ::setrlimit(RLIMIT_FSIZE, &previous);
    QVERIFY(!error.ok());
    QCOMPARE(bytesOf(target), QByteArray("old"));
    QCOMPARE(names(), (QStringList{"source", "target"}));
}

void TestFileOperations::an_existing_target_is_kept_when_not_to_be_overwritten()
{
    const QString target = write("target", "old");
    FileCopyOptions options;
    options.overwrite = false;
    QCOMPARE(copyFile(write("source", "new"), target, options).kind, FileErrorKind::AlreadyExists);
    QCOMPARE(bytesOf(target), QByteArray("old"));
}

void TestFileOperations::a_file_is_not_copied_onto_itself()
{
    const QString source = write("source", "content");
    QVERIFY(QFile::link(QStringLiteral("source"), place("link")));
    QCOMPARE(copyFile(source, place("link"), {}).kind, FileErrorKind::SameFile);
    QCOMPARE(bytesOf(source), QByteArray("content"));
}

void TestFileOperations::a_symbolic_link_is_copied_as_a_link_when_asked()
{
    QVERIFY(QFile::link(QStringLiteral("somewhere/else"), place("link")));
    FileCopyOptions options;
    options.copyLinkItself = true;
    QVERIFY(copyFile(place("link"), place("copy"), options).ok());
    QCOMPARE(QFileInfo(place("copy")).readSymLink(), QStringLiteral("somewhere/else"));
}

void TestFileOperations::the_backup_is_named_as_chosen()
{
    BackupSettings settings;
    const QString path = QStringLiteral("/home/abc.txt");
    QCOMPARE(backupPath(path, settings), QStringLiteral("/home/abc.~txt"));
    settings.naming = BackupNaming::PrependTilde;
    QCOMPARE(backupPath(path, settings), QStringLiteral("/home/~abc.txt"));
    settings.naming = BackupNaming::BakExtension;
    QCOMPARE(backupPath(path, settings), QStringLiteral("/home/abc.bak.txt"));
    settings.naming = BackupNaming::ReplaceExtension;
    QCOMPARE(backupPath(path, settings), QStringLiteral("/home/abc.bak"));
    QCOMPARE(backupPath(QStringLiteral("/home/.profile"), settings), QStringLiteral("/home/.profile.bak"));
    QCOMPARE(backupPath(QStringLiteral("/home/abc.bak"), settings), QStringLiteral("/home/abc.bak.bak"));
    settings.naming = BackupNaming::AppendTilde;
    QCOMPARE(backupPath(path, settings), QStringLiteral("/home/abc.txt~"));
    settings.naming = BackupNaming::OwnFolder;
    settings.folder = QStringLiteral("/backups");
    QCOMPARE(backupPath(path, settings), QStringLiteral("/backups/abc.txt"));
}

void TestFileOperations::a_copy_backs_up_the_file_it_overwrites()
{
    const QString target = write("target", "old");
    FileCopyOptions options;
    options.backup.beforeCopy = true;
    options.backup.naming = BackupNaming::OwnFolder;
    options.backup.folder = place("backups/mine");
    QVERIFY(copyFile(write("source", "new"), target, options).ok());
    QCOMPARE(bytesOf(target), QByteArray("new"));
    QCOMPARE(bytesOf(place("backups/mine/target")), QByteArray("old"));
}

void TestFileOperations::a_file_goes_to_the_trash_and_is_deleted_for_good()
{
    // The trash of this test lies in its own folder.
    const QByteArray previous = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", place("data").toUtf8());
    QVERIFY(QDir().mkpath(place("data")));
    const FileError error = moveToTrash(write("a.txt", "x"));
    previous.isNull() ? qunsetenv("XDG_DATA_HOME") : qputenv("XDG_DATA_HOME", previous);
    QVERIFY2(error.ok(), qPrintable(error.reason));
    QVERIFY(!QFile::exists(place("a.txt")));
    QCOMPARE(bytesOf(place("data/Trash/files/a.txt")), QByteArray("x"));

    QVERIFY(deletePermanently(write("b.txt", "x")).ok());
    QVERIFY(!QFile::exists(place("b.txt")));
    QCOMPARE(deletePermanently(place("b.txt")).kind, FileErrorKind::NotFound);
    QCOMPARE(deletePermanently(place("data")).kind, FileErrorKind::FolderNotEmpty);
}

QTEST_GUILESS_MAIN(TestFileOperations)
#include "test_file_operations.moc"
