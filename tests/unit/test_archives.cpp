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


#include "../own_folders.h"
#include "../archive_files.h"
#include "files/atomic_file_writer.h"
#include "files/block_reader.h"
#include "folders/folder_comparison.h"
#include "folders/local_folder_source.h"
#include "operations/disk_item.h"
#include "operations/operation_engine.h"
#include "places/archive_child.h"
#include "places/archive_passwords.h"
#include "places/archive_types.h"
#include "places/places.h"

#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <csignal>
#include <sys/resource.h>

// --- Version ------------------------------------------------------------
// test_archives.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

using namespace chrono_compare;
using namespace chrono_compare::operations;
using chrono_compare::folders::ArchiveHandling;
using chrono_compare::folders::FolderComparison;
using chrono_compare::folders::FolderNode;
using chrono_compare::folders::FolderSettings;
using chrono_compare::folders::ItemStatus;
using chrono_compare::folders::LocalFolderSource;
using chrono_compare::folders::Side;

namespace {

class Person : public OperationListener
{
public:
    Answer ask(const Question& question) override
    {
        asked |= question.reasons;
        return answer;
    }
    ErrorAnswer askAfterError(const FailedItem& item) override
    {
        errors.append(item.error.reason);
        return ErrorAnswer::Skip;
    }
    void progressed(const Progress&) override {}
    void logged(const LogEntry&) override {}

    QStringList errors;
    QuestionReasons asked{};
    Answer answer = Answer::Yes;
};

// Made by a common program, with the password "sesame"; the names are encrypted too.
const QByteArray encrypted7z = QByteArray::fromBase64(
    "N3q8ryccAASnJsQ1sAAAAAAAAAA+AAAAAAAAAIXlvcZ6jQpQx+GCeF7BiXHHVVxiLfvihbS2w5KP3f6cUcfJkkSRz9Hmfo1h4+AR"
    "eaEkB+VZUxG793GQwQOnFieeWmoaRtu4NF9+7ojuAg+mlIGUZV87aRPb0DznpkRaY7qa9b7H8OY2zG2OJxkxsrPJnezFG5T1AqdB"
    "YTA478LNs/tTCjcxj5rx60U3T2SlkJJFBTFLuyXGNCmCvggGI6W6pGT5HoBQYNoeGmvanJvO2vuNmxcGIAEJgJAABwsBAAIkBvEH"
    "ARJTDxW9b4mRUjM0LRN03Y8pRscjAwEBBV0AEAAAAQAMgJCAsgoBEdGo0gAA");

// Compressed by gzip.
const QByteArray wimImage = QByteArray::fromBase64(
    "H4sICLf+BmsCA3cud2ltAPMNDvf0ZWBguADEDLyMDA0MEJBzcXZmnMyh0Nv2+71c/lT6MDKAIAPDNIg0020mCAPKZ9gC4TMVMqPw"
    "6Q6KU5Pz81K4gFRRaolCSWpFCRcHVCoDSgs0/HX8DwQVRBrJz7xh3ceau4ykOgVmvkLDlkaQfQwk2lf9rt9awk9ORP573j+zOdbd"
    "fwKe+aCr5WJIYtBjKAHaVYJhL8yfBUS6fPap9UT7k4MhhSGfIZmhGItcA4X+3hRRJVosPeWV7JzvPAJym3ilW548RFcrwJAHtL+E"
    "IRXD9wjADqUvoPEhCRlb6PJAVVyH0jwoOrC56wcktJgeQ1VC+VAdyzSvu3MveMJuX9jCXBxsxmL6ztTl/z8bhnAGTwZfBjsGG4YQ"
    "Bn8gdmTwYXBiiASyXBmCgeIWQGgIlNXHIW8D1u/I4A7kKwDZfgwuQFYEgy2DElCfEliFH1DeFyhqBzUJwbcBqvZkCGJwBpodChQP"
    "gavBFLdhcAOK+QD1IYsagVVjk8HlI0MGS7z+cQba6woUDwGa6Q82yxPuWg8g2x1IBgDlg8C2GABj3ABopgsQmgP1ukHdj6nSBmiT"
    "PzC8UfU6Ak12ApKmQNoSSIL0oqsDieFzlQ9QPBgo4guUAYUbKDScB50PSHGlPlKqgvBh6RQAvtdRcSUGAAA=");

const QList<ArchivedFile> twoFiles{{"docs/", {}, 1'000'000'000, 0755},
                                   {"docs/a.txt", "first", 1'000'000'100, 0640},
                                   {"run.sh", "second", 1'000'000'200, 0755}};

} // namespace

class TestArchives : public QObject
{
    Q_OBJECT

    const OwnFolders m_ownFolders{};

private slots:
    void init();
    void cleanup();

    void archives_are_folders_data();
    void archives_are_folders();
    void a_compressed_file_is_one_file();
    void an_archive_in_an_archive_opens();
    void names_that_lead_out_are_left_out();
    void a_damaged_archive_fails_alone();
    void a_protected_zip_asks_once();
    void a_protected_7z_is_read_by_a_child();
    void a_wim_is_read_by_a_child();

    void files_go_into_and_out_of_a_zip_data();
    void files_go_into_and_out_of_a_zip();
    void what_is_not_touched_keeps_its_order_time_and_permissions();
    void a_folder_is_deleted_in_a_zip();
    void a_move_into_a_zip_removes_its_source_when_the_zip_is_safe();
    void files_are_exchanged_with_those_in_a_zip();
    void an_exchange_on_a_full_disk_keeps_both();
    void files_of_two_archives_are_not_exchanged();
    void deleting_in_an_archive_for_good_is_asked();
    void a_part_of_an_archive_makes_a_new_one_on_the_other_side();
    void an_archive_in_an_archive_is_changed();
    void a_kind_that_is_only_read_is_not_changed();
    void a_cancelled_operation_leaves_the_archive();
    void a_full_disk_leaves_the_archive();
    void an_archive_changed_meanwhile_is_not_replaced();
    void a_file_opened_from_an_archive_is_saved_into_it();

    void an_archive_is_opened_in_a_comparison();
    void archives_are_compared_as_folders();

private:
    QString place(const QString& name) const { return m_folder->filePath(name); }
    void write(const QString& name, const QByteArray& bytes) const;
    QByteArray bytes(const QString& path) const;
    QStringList names(const QString& path) const;
    Action action(ActionKind kind, const QString& source, const QString& target = {}) const;
    OperationResult run(const QList<Action>& actions, std::stop_token stop = {});

    std::unique_ptr<QTemporaryDir> m_folder;
    Person m_person;
    int m_asked = 0;
};

void TestArchives::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
    m_person = {};
    m_asked = 0;
}

void TestArchives::cleanup()
{
    places::closeAll();
    places::passwords::setAsker({});
    places::passwords::forgetRefusals();
}

void TestArchives::write(const QString& name, const QByteArray& bytes) const
{
    QFile file(place(name));
    QVERIFY(QDir().mkpath(QFileInfo(file).path()));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(bytes);
}

QByteArray TestArchives::bytes(const QString& path) const
{
    const FileResult<BlockReader> reader = BlockReader::open(path);
    return reader.ok() ? *reader.value->read(0, reader.value->size()).value : "error: " + reader.error.reason.toUtf8();
}

QStringList TestArchives::names(const QString& path) const
{
    const FileResult<FolderNames> names = namesInFolder(path, {});
    return names.ok() ? names.value->names : QStringList{names.error.reason};
}

Action TestArchives::action(ActionKind kind, const QString& source, const QString& target) const
{
    Action action;
    action.kind = kind;
    action.source = source;
    action.target = target;
    return action;
}

OperationResult TestArchives::run(const QList<Action>& actions, std::stop_token stop)
{
    OperationRequest request;
    request.actions = actions;
    request.useTrash = false;
    return OperationEngine(request, m_person, stop).run();
}

void TestArchives::archives_are_folders_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("format");
    QTest::addColumn<int>("filter");
    QTest::newRow("zip") << "a.zip" << ARCHIVE_FORMAT_ZIP << 0;
    QTest::newRow("7z") << "a.7z" << ARCHIVE_FORMAT_7ZIP << 0;
    QTest::newRow("tar") << "a.tar" << ARCHIVE_FORMAT_TAR << 0;
    QTest::newRow("tar.gz") << "a.tar.gz" << ARCHIVE_FORMAT_TAR << ARCHIVE_FILTER_GZIP;
    QTest::newRow("tar.zst") << "a.tzst" << ARCHIVE_FORMAT_TAR << ARCHIVE_FILTER_ZSTD;
    QTest::newRow("iso") << "a.iso" << ARCHIVE_FORMAT_ISO9660 << 0;
}

void TestArchives::archives_are_folders()
{
    QFETCH(QString, name);
    QFETCH(int, format);
    QFETCH(int, filter);
    QVERIFY(writeArchive(place(name), twoFiles, format, filter));
    const QString archive = place(name);
    QCOMPARE(names(archive), (QStringList{"docs", "run.sh"}));
    QCOMPARE(names(archive + "/docs"), QStringList{"a.txt"});
    QCOMPARE(bytes(archive + "/docs/a.txt"), QByteArray("first"));
    QCOMPARE(bytes(archive + "/run.sh"), QByteArray("second"));
    QCOMPARE(lookAt(archive + "/run.sh").modified().toSecsSinceEpoch(), 1'000'000'200);
    QCOMPARE(lookAt(archive + "/run.sh").size(), 6);
    QVERIFY(!lookAt(archive + "/none").exists);
    QVERIFY(lookAt(archive + "/none").error.ok());
}

void TestArchives::a_compressed_file_is_one_file()
{
    QVERIFY(writeArchive(place("notes.txt.gz"), {{"x", "a long story"}}, ARCHIVE_FORMAT_RAW, ARCHIVE_FILTER_GZIP));
    QCOMPARE(names(place("notes.txt.gz")), QStringList{"notes.txt"});
    QCOMPARE(lookAt(place("notes.txt.gz/notes.txt")).size(), 12);
    QCOMPARE(bytes(place("notes.txt.gz/notes.txt")), QByteArray("a long story"));
    // A file that only has the name is none.
    write("plain.gz", "only text");
    QVERIFY(!namesInFolder(place("plain.gz"), {}).ok());
}

void TestArchives::an_archive_in_an_archive_opens()
{
    QVERIFY(writeArchive(place("in.tar.gz"), twoFiles, ARCHIVE_FORMAT_TAR, ARCHIVE_FILTER_GZIP));
    QVERIFY(writeArchive(place("out.zip"), {{"sub/in.tar.gz", bytes(place("in.tar.gz"))}}, ARCHIVE_FORMAT_ZIP));
    QCOMPARE(names(place("out.zip/sub/in.tar.gz")), (QStringList{"docs", "run.sh"}));
    QCOMPARE(bytes(place("out.zip/sub/in.tar.gz/docs/a.txt")), QByteArray("first"));
    QVERIFY(lookAt(place("out.zip/sub/in.tar.gz")).isRegular());
}

void TestArchives::names_that_lead_out_are_left_out()
{
    QVERIFY(writeArchive(place("evil.tar"),
                         {{"../../out.txt", "x"},
                          {"good.txt", "x"},
                          {"link", {}, 1, 0777, "/etc"},
                          {"link/passwd", "x"},
                          {"a/../../b", "x"}},
                         ARCHIVE_FORMAT_TAR));
    QCOMPARE(names(place("evil.tar")), (QStringList{"good.txt", "link"}));
    QVERIFY(lookAt(place("evil.tar/link"), true).isLink());
    QVERIFY(!lookAt(place("evil.tar/link/passwd")).exists);
}

void TestArchives::a_damaged_archive_fails_alone()
{
    QVERIFY(writeArchive(place("a.tar.gz"), {{"big", QByteArray(200'000, 'x') + "end"}}, ARCHIVE_FORMAT_TAR,
                         ARCHIVE_FILTER_GZIP));
    QFile file(place("a.tar.gz"));
    QVERIFY(file.resize(file.size() / 2));
    QVERIFY(!namesInFolder(place("a.tar.gz"), {}).ok());
    write("b.zip", "this is no archive");
    QVERIFY(!namesInFolder(place("b.zip"), {}).ok());
    write("c.wim", "MSWIM\0\0\0 and then nothing");
    QVERIFY(!namesInFolder(place("c.wim"), {}).ok());
    write("d.chm", "ITSF and then nothing of it");
    QVERIFY(!namesInFolder(place("d.chm"), {}).ok());
}

void TestArchives::a_protected_zip_asks_once()
{
    QVERIFY(writeArchive(place("p.zip"), twoFiles, ARCHIVE_FORMAT_ZIP, 0, "sesame"));
    places::passwords::setAsker([this](const QString&, bool, const places::StopRequested&) {
        return ++m_asked == 1 ? QStringLiteral("wrong") : QStringLiteral("sesame");
    });
    QCOMPARE(names(place("p.zip")), (QStringList{"docs", "run.sh"}));
    QCOMPARE(bytes(place("p.zip/run.sh")), QByteArray("second"));
    QCOMPARE(m_asked, 2);
    QCOMPARE(bytes(place("p.zip/docs/a.txt")), QByteArray("first"));
    QCOMPARE(m_asked, 2);
}

void TestArchives::a_protected_7z_is_read_by_a_child()
{
    write("e.7z", encrypted7z);
    QVERIFY(!namesInFolder(place("e.7z"), {}).ok()); // nobody gives the password
    places::passwords::setAsker([this](const QString&, bool, const places::StopRequested&) {
        return ++m_asked == 1 ? QStringLiteral("wrong") : QStringLiteral("sesame");
    });
    QCOMPARE(names(place("e.7z")), (QStringList{"b.txt", "docs"}));
    QCOMPARE(bytes(place("e.7z/docs/note.txt")), QByteArray("secret text\n"));
    QCOMPARE(m_asked, 2);
}

void TestArchives::a_wim_is_read_by_a_child()
{
    write("w.gz", wimImage);
    write("w.wim", bytes(place("w.gz/w")));
    QCOMPARE(names(place("w.wim")), (QStringList{"b.txt", "docs"}));
    QCOMPARE(bytes(place("w.wim/docs/note.txt")), QByteArray("secret text\n"));
    QCOMPARE(bytes(place("w.wim/b.txt")), QByteArray("second\n"));
}

void TestArchives::files_go_into_and_out_of_a_zip_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("format");
    QTest::addColumn<int>("filter");
    QTest::newRow("zip") << "a.zip" << ARCHIVE_FORMAT_ZIP << 0;
    QTest::newRow("7z") << "a.7z" << ARCHIVE_FORMAT_7ZIP << 0;
    QTest::newRow("tar.xz") << "a.tar.xz" << ARCHIVE_FORMAT_TAR << ARCHIVE_FILTER_XZ;
}

void TestArchives::files_go_into_and_out_of_a_zip()
{
    QFETCH(QString, name);
    QFETCH(int, format);
    QFETCH(int, filter);
    const QString archive = place(name);
    QVERIFY(writeArchive(archive, twoFiles, format, filter));
    write("new/x.txt", "new text");
    write("new/deep/y.txt", "");
    const OperationResult result = run({action(ActionKind::Copy, place("new"), archive + "/new"),
                                        action(ActionKind::Copy, place("new/x.txt"), archive + "/docs/a.txt"),
                                        action(ActionKind::Rename, archive + "/run.sh", archive + "/go.sh"),
                                        action(ActionKind::NewFolder, {}, archive + "/empty"),
                                        action(ActionKind::Copy, archive + "/docs", place("docs"))});
    QCOMPARE(m_person.errors, QStringList());
    QCOMPARE(result.failed, 0);
    QCOMPARE(names(archive), (QStringList{"docs", "empty", "go.sh", "new"}));
    QCOMPARE(bytes(archive + "/docs/a.txt"), QByteArray("new text"));
    QCOMPARE(bytes(archive + "/go.sh"), QByteArray("second"));
    QCOMPARE(bytes(archive + "/new/x.txt"), QByteArray("new text"));
    QCOMPARE(names(archive + "/new/deep"), QStringList{"y.txt"});
    QCOMPARE(bytes(place("docs/a.txt")), QByteArray("new text"));
    QVERIFY(readArchive(archive).size() >= 7); // other programs can read it too
}

void TestArchives::what_is_not_touched_keeps_its_order_time_and_permissions()
{
    const QString archive = place("a.zip");
    QVERIFY(writeArchive(archive,
                         {{"z.txt", "z", 1'100'000'000, 0600}, {"m.sh", "m", 1'200'000'000, 0755}, {"a.txt", "a"}},
                         ARCHIVE_FORMAT_ZIP));
    write("new.txt", "changed");
    QCOMPARE(run({action(ActionKind::Copy, place("new.txt"), archive + "/m.sh"),
                  action(ActionKind::Copy, place("new.txt"), archive + "/added.txt")})
                 .failed,
             0);
    const QList<ArchivedFile> files = readArchive(archive);
    QCOMPARE(archiveNames(archive), (QByteArrayList{"z.txt", "m.sh", "a.txt", "added.txt"}));
    QCOMPARE(files.at(0).seconds, 1'100'000'000);
    QCOMPARE(files.at(0).permissions, 0600);
    QCOMPARE(files.at(1).bytes, QByteArray("changed"));
    QCOMPARE(files.at(2).seconds, 1'000'000'000);
}

void TestArchives::a_folder_is_deleted_in_a_zip()
{
    const QString archive = place("a.zip");
    QVERIFY(writeArchive(archive, {{"docs/deep/a.txt", "a"}, {"docs/b.txt", "b"}, {"c.txt", "c"}}, ARCHIVE_FORMAT_ZIP));
    QCOMPARE(run({action(ActionKind::Delete, archive + "/docs")}).failed, 0);
    QCOMPARE(archiveNames(archive), QByteArrayList{"c.txt"});
}

void TestArchives::a_move_into_a_zip_removes_its_source_when_the_zip_is_safe()
{
    const QString archive = place("a.zip");
    QVERIFY(writeArchive(archive, twoFiles, ARCHIVE_FORMAT_ZIP));
    write("moved/x.txt", "x");
    QCOMPARE(run({action(ActionKind::Move, place("moved"), archive + "/moved")}).failed, 0);
    QVERIFY(!QFile::exists(place("moved")));
    QCOMPARE(bytes(archive + "/moved/x.txt"), QByteArray("x"));
    QCOMPARE(run({action(ActionKind::Move, archive + "/moved", place("back"))}).failed, 0);
    QCOMPARE(bytes(place("back/x.txt")), QByteArray("x"));
    QCOMPARE(names(archive), (QStringList{"docs", "run.sh"}));
}

void TestArchives::files_are_exchanged_with_those_in_a_zip()
{
    const QString archive = place("a.zip");
    QVERIFY(writeArchive(archive, twoFiles, ARCHIVE_FORMAT_ZIP));
    write("run.sh", "from the disk");
    QCOMPARE(run({action(ActionKind::Exchange, place("run.sh"), archive + "/run.sh")}).failed, 0);
    QCOMPARE(bytes(place("run.sh")), QByteArray("second"));
    QCOMPARE(bytes(archive + "/run.sh"), QByteArray("from the disk"));
}

void TestArchives::an_exchange_on_a_full_disk_keeps_both()
{
    const QString archive = place("a.zip");
    const QByteArray big(100'000, 'x');
    QVERIFY(writeArchive(archive, {{"big.txt", big}}, ARCHIVE_FORMAT_ZIP));
    const QByteArray before = bytes(archive);
    write("big.txt", "small");
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit old{};
    ::getrlimit(RLIMIT_FSIZE, &old);
    // The new archive would fit; its old content would not fit beside the file on the disk.
    const rlimit full{50'000, old.rlim_max};
    ::setrlimit(RLIMIT_FSIZE, &full);
    const OperationResult result = run({action(ActionKind::Exchange, place("big.txt"), archive + "/big.txt")});
    ::setrlimit(RLIMIT_FSIZE, &old);
    QVERIFY(result.failed > 0);
    QCOMPARE(bytes(archive), before);
    QCOMPARE(bytes(place("big.txt")), QByteArray("small"));
    QCOMPARE(QDir(m_folder->path()).entryList(QDir::Files | QDir::Hidden), (QStringList{"a.zip", "big.txt"}));
}

void TestArchives::files_of_two_archives_are_not_exchanged()
{
    QVERIFY(writeArchive(place("a.zip"), twoFiles, ARCHIVE_FORMAT_ZIP));
    QVERIFY(writeArchive(place("b.zip"), {{"run.sh", "other"}}, ARCHIVE_FORMAT_ZIP));
    const QByteArray a = bytes(place("a.zip"));
    const QByteArray b = bytes(place("b.zip"));
    QVERIFY(run({action(ActionKind::Exchange, place("a.zip/run.sh"), place("b.zip/run.sh"))}).failed > 0);
    QCOMPARE(bytes(place("a.zip")), a);
    QCOMPARE(bytes(place("b.zip")), b);
}

void TestArchives::deleting_in_an_archive_for_good_is_asked()
{
    const QString archive = place("a.zip");
    QVERIFY(writeArchive(archive, twoFiles, ARCHIVE_FORMAT_ZIP));
    OperationRequest request;
    request.actions = {action(ActionKind::Delete, archive + "/run.sh")};
    request.useTrash = true;
    m_person.answer = Answer::No;
    OperationEngine(request, m_person, {}).run();
    QVERIFY(m_person.asked.testFlag(QuestionReason::NoTrash));
    QCOMPARE(bytes(archive + "/run.sh"), QByteArray("second"));
    m_person.answer = Answer::Yes;
    OperationEngine(request, m_person, {}).run();
    QCOMPARE(archiveNames(archive).contains("run.sh"), false);
}

void TestArchives::a_part_of_an_archive_makes_a_new_one_on_the_other_side()
{
    QVERIFY(QDir().mkpath(place("left")) && QDir().mkpath(place("right")));
    QVERIFY(writeArchive(place("left/a.zip"), twoFiles, ARCHIVE_FORMAT_ZIP));
    QCOMPARE(run({action(ActionKind::Copy, place("left/a.zip/docs/a.txt"), place("right/a.zip/docs/a.txt"))}).failed, 0);
    QVERIFY(QFileInfo(place("right/a.zip")).isFile());
    QCOMPARE(bytes(place("right/a.zip/docs/a.txt")), QByteArray("first"));
}

void TestArchives::an_archive_in_an_archive_is_changed()
{
    QVERIFY(writeArchive(place("in.zip"), twoFiles, ARCHIVE_FORMAT_ZIP));
    QVERIFY(writeArchive(place("out.tar"), {{"in.zip", bytes(place("in.zip"))}, {"other", "o"}}, ARCHIVE_FORMAT_TAR));
    write("new.txt", "new");
    QCOMPARE(run({action(ActionKind::Copy, place("new.txt"), place("out.tar/in.zip/new.txt"))}).failed, 0);
    QCOMPARE(names(place("out.tar/in.zip")), (QStringList{"docs", "new.txt", "run.sh"}));
    QCOMPARE(bytes(place("out.tar/in.zip/new.txt")), QByteArray("new"));
    QCOMPARE(bytes(place("out.tar/other")), QByteArray("o"));
}

void TestArchives::a_kind_that_is_only_read_is_not_changed()
{
    QVERIFY(writeArchive(place("a.iso"), twoFiles, ARCHIVE_FORMAT_ISO9660));
    const QByteArray before = bytes(place("a.iso"));
    write("new.txt", "new");
    QCOMPARE(run({action(ActionKind::Copy, place("new.txt"), place("a.iso/new.txt"))}).failed, 1);
    QCOMPARE(m_person.errors.size(), 1);
    QCOMPARE(bytes(place("a.iso")), before);
}

void TestArchives::a_cancelled_operation_leaves_the_archive()
{
    const QString archive = place("a.zip");
    QVERIFY(writeArchive(archive, twoFiles, ARCHIVE_FORMAT_ZIP));
    const QByteArray before = bytes(archive);
    write("moved.txt", "x");
    std::stop_source stop;
    // Cancelled while the second file is asked about.
    class Cancelling : public Person
    {
    public:
        explicit Cancelling(std::stop_source& stop) : m_stop(stop) {}
        void progressed(const Progress& progress) override
        {
            if (progress.filesDone == 1) {
                m_stop.request_stop();
            }
        }

    private:
        std::stop_source& m_stop;
    } person(stop);
    OperationRequest request;
    request.useTrash = false;
    request.actions = {action(ActionKind::Move, place("moved.txt"), archive + "/moved.txt"),
                       action(ActionKind::Delete, archive + "/run.sh")};
    const OperationResult result = OperationEngine(request, person, stop.get_token()).run();
    QVERIFY(result.cancelled);
    QCOMPARE(result.done, 0);
    QCOMPARE(bytes(archive), before);
    QVERIFY(QFile::exists(place("moved.txt")));
    QCOMPARE(QDir(m_folder->path()).entryList(QDir::Files | QDir::Hidden), (QStringList{"a.zip", "moved.txt"}));
}

void TestArchives::a_full_disk_leaves_the_archive()
{
    const QString archive = place("a.tar");
    QVERIFY(writeArchive(archive, {{"big", QByteArray(100'000, 'x')}}, ARCHIVE_FORMAT_TAR));
    const QByteArray before = bytes(archive);
    write("more.txt", QByteArray(60'000, 'y'));
    // No file may become larger than this, as on a disk with no more room.
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit old{};
    ::getrlimit(RLIMIT_FSIZE, &old);
    const rlimit full{100'000, old.rlim_max};
    ::setrlimit(RLIMIT_FSIZE, &full);
    const OperationResult result = run({action(ActionKind::Move, place("more.txt"), archive + "/more.txt")});
    ::setrlimit(RLIMIT_FSIZE, &old);
    QVERIFY(result.failed > 0);
    QCOMPARE(result.done, 0);
    QCOMPARE(bytes(archive), before);
    QVERIFY(QFile::exists(place("more.txt")));
    QCOMPARE(QDir(m_folder->path()).entryList(QDir::Files | QDir::Hidden), (QStringList{"a.tar", "more.txt"}));
}

void TestArchives::an_archive_changed_meanwhile_is_not_replaced()
{
    const QString archive = place("a.zip");
    QVERIFY(writeArchive(archive, twoFiles, ARCHIVE_FORMAT_ZIP));
    places::PlaceWork work;
    const std::optional<places::PlacePath> path = places::find(archive + "/run.sh");
    QVERIFY(path);
    QVERIFY(places::change(*path, [&](places::PlaceEdit& edit) { return edit.remove(path->inside); }).ok());
    QVERIFY(writeArchive(archive, {{"other", "from another program"}}, ARCHIVE_FORMAT_ZIP));
    QCOMPARE(work.commit(work.next(), {}, {}).kind, FileErrorKind::ChangedOnDisk);
    QCOMPARE(archiveNames(archive), QByteArrayList{"other"});
}

void TestArchives::a_file_opened_from_an_archive_is_saved_into_it()
{
    const QString archive = place("a.tar.gz");
    QVERIFY(writeArchive(archive, twoFiles, ARCHIVE_FORMAT_TAR, ARCHIVE_FILTER_GZIP));
    const QString path = archive + "/run.sh";
    const std::optional<FileStamp> read = fileStamp(path);
    QVERIFY(read && read->exists);
    AtomicFileWriter writer;
    QVERIFY(writer.open(path, {}).ok());
    QVERIFY(writer.write("edited").ok());
    AtomicFileWriter::CommitOptions options;
    options.expected = read;
    QVERIFY(writer.commit(options).ok());
    QCOMPARE(bytes(path), QByteArray("edited"));
    QCOMPARE(fileStamp(path), std::optional(writer.writtenStamp()));
    QCOMPARE(readArchive(archive).at(2).permissions, 0755);
    // Somebody else's change is seen.
    QVERIFY(writer.open(path, {}).ok());
    QVERIFY(writer.write("again").ok());
    QCOMPARE(writer.commit(options).kind, FileErrorKind::ChangedOnDisk);
    QCOMPARE(bytes(path), QByteArray("edited"));
}

void TestArchives::an_archive_is_opened_in_a_comparison()
{
    QVERIFY(QDir().mkpath(place("left")) && QDir().mkpath(place("right")));
    QVERIFY(writeArchive(place("left/a.zip"), {{"same", "s"}, {"changed", "one"}}, ARCHIVE_FORMAT_ZIP));
    QVERIFY(writeArchive(place("right/a.zip"), {{"same", "s"}, {"changed", "longer"}, {"extra", "x"}},
                         ARCHIVE_FORMAT_ZIP));
    FolderComparison comparison(FolderComparison::Kind::Compare);
    comparison.start(std::make_shared<LocalFolderSource>(place("left")),
                     std::make_shared<LocalFolderSource>(place("right")), nullptr, FolderSettings{});
    QTRY_VERIFY(!comparison.isScanning());
    const FolderNode* archive = comparison.root()->children.at(0).get();
    QVERIFY(!archive->isFolder);
    QVERIFY(FolderComparison::canOpenArchive(*archive));
    comparison.openArchive(archive);
    QTRY_VERIFY(!comparison.isScanning() && comparison.comparisonsLeft() == 0);
    QVERIFY(archive->isFolder);
    QCOMPARE(archive->children.size(), std::size_t(3));
    QCOMPARE(archive->children.at(0)->status[0], ItemStatus::Different);
    QCOMPARE(archive->children.at(1)->status[0], ItemStatus::RightOrphan);
    QCOMPARE(archive->children.at(2)->status[0], ItemStatus::Same);
    // It stays open when the folder is read again.
    comparison.refreshAll();
    QTRY_VERIFY(!comparison.isScanning());
    QVERIFY(comparison.root()->children.at(0)->isFolder);
}

void TestArchives::archives_are_compared_as_folders()
{
    QVERIFY(QDir().mkpath(place("left")));
    QVERIFY(writeArchive(place("left/a.tar.gz"), {{"same", "s"}, {"changed", "one"}}, ARCHIVE_FORMAT_TAR,
                         ARCHIVE_FILTER_GZIP));
    QVERIFY(writeArchive(place("right.zip"), {{"a.tar.gz/no", "folder"}, {"b.txt", "b"}}, ARCHIVE_FORMAT_ZIP));
    write("left/b.txt", "c");
    FolderSettings settings;
    settings.handling.archives = ArchiveHandling::AsFolders;
    settings.comparison.compareTimestamps = false;
    settings.comparison.compareContents = true;
    settings.comparison.contentMethod = folders::ContentMethod::Binary;
    FolderComparison comparison(FolderComparison::Kind::Compare);
    // The right side is an archive itself.
    comparison.start(std::make_shared<LocalFolderSource>(place("left")),
                     std::make_shared<LocalFolderSource>(place("right.zip")), nullptr, settings);
    QTRY_VERIFY(!comparison.isScanning() && comparison.comparisonsLeft() == 0);
    const FolderNode* root = comparison.root();
    QCOMPARE(root->children.size(), std::size_t(2));
    QCOMPARE(root->children.at(0)->children.size(), std::size_t(3));
    QCOMPARE(root->children.at(1)->status[0], ItemStatus::Different);
    QCOMPARE(root->children.at(1)->contents[0], folders::ContentResult::BinaryDifferent);
}

int main(int argc, char* argv[])
{
    if (const std::optional<int> ended = places::runArchiveChild(argc, argv)) {
        return *ended;
    }
    QCoreApplication application(argc, argv);
    TestArchives test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_archives.moc"
