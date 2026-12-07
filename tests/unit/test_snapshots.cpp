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
#include "folders/folder_comparison.h"
#include "folders/local_folder_source.h"
#include "folders/name_filter.h"
#include "frame/dropped_paths.h"
#include "operations/disk_item.h"
#include "operations/item_transfer.h"
#include "places/places.h"
#include "snapshots/save_snapshot.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

// --- Version ------------------------------------------------------------
// test_snapshots.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

using namespace chrono_compare;
using namespace chrono_compare::folders;

class TestSnapshots : public QObject
{
    Q_OBJECT

    const OwnFolders m_ownFolders{};

private slots:
    void init();
    void cleanup() { places::closeAll(); }

    void a_snapshot_lists_the_folder();
    void a_changed_file_is_found_by_its_crc();
    void without_crcs_contents_are_not_compared();
    void contents_of_archives_and_filters();
    void a_snapshot_cannot_be_changed();
    void a_cancelled_or_damaged_snapshot();
    void a_snapshot_alone_is_compared_with_its_folder();

private:
    QString place(const QString& name) const { return m_folder->filePath(name); }
    void write(const QString& name, const QByteArray& bytes) const;
    SnapshotResult save(SnapshotRequest request = {}) const;
    void compare(FolderComparison& comparison, ContentMethod method) const;

    std::unique_ptr<QTemporaryDir> m_folder;
};

void TestSnapshots::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    write("data/a.txt", "first");
    write("data/sub/b.txt", "second");
    QVERIFY(QDir().mkpath(place("data/empty")));
}

void TestSnapshots::write(const QString& name, const QByteArray& bytes) const
{
    QVERIFY(QDir().mkpath(QFileInfo(place(name)).path()));
    QFile file(place(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(bytes);
    file.flush();
    file.setFileTime(QDateTime::fromSecsSinceEpoch(1'500'000'000), QFileDevice::FileModificationTime);
}

SnapshotResult TestSnapshots::save(SnapshotRequest request) const
{
    request.folder = place("data");
    request.target = place("data.ccss");
    return saveSnapshot(request, {}, {});
}

void TestSnapshots::compare(FolderComparison& comparison, ContentMethod method) const
{
    FolderSettings settings;
    settings.comparison.compareContents = true;
    settings.comparison.contentMethod = method;
    comparison.start(std::make_shared<LocalFolderSource>(place("data.ccss")),
                     std::make_shared<LocalFolderSource>(place("data")), nullptr, settings);
    QTRY_VERIFY(!comparison.isScanning() && comparison.comparisonsLeft() == 0);
}

void TestSnapshots::a_snapshot_lists_the_folder()
{
    const SnapshotResult result = save();
    QVERIFY(result.error.ok() && result.problems.isEmpty());
    QCOMPARE(result.items, 5 - 1);
    QCOMPARE(operations::namesInFolder(place("data.ccss"), {}).value->names, (QStringList{"a.txt", "empty", "sub"}));
    const operations::DiskItem file = operations::lookAt(place("data.ccss/sub/b.txt"));
    QCOMPARE(file.size(), 6);
    QCOMPARE(file.modified().toSecsSinceEpoch(), 1'500'000'000);
    SnapshotRequest request;
    request.emptyFolders = false;
    QVERIFY(save(request).error.ok());
    QCOMPARE(operations::namesInFolder(place("data.ccss"), {}).value->names, (QStringList{"a.txt", "sub"}));
}

void TestSnapshots::a_changed_file_is_found_by_its_crc()
{
    SnapshotRequest request;
    request.crcs = true;
    QVERIFY(save(request).error.ok());
    write("data/a.txt", "FIRST"); // of the same size and time
    FolderComparison comparison(FolderComparison::Kind::Compare);
    compare(comparison, ContentMethod::Crc);
    const FolderNode* root = comparison.root();
    QCOMPARE(root->children.size(), std::size_t(3));
    QCOMPARE(root->children.at(2)->status[0], ItemStatus::Different);
    QCOMPARE(root->children.at(1)->children.at(0)->status[0], ItemStatus::Same);
}

void TestSnapshots::without_crcs_contents_are_not_compared()
{
    QVERIFY(save().error.ok());
    FolderComparison comparison(FolderComparison::Kind::Compare);
    compare(comparison, ContentMethod::Binary);
    QCOMPARE(comparison.root()->children.at(2)->status[0], ItemStatus::Same);
    comparison.compareContents(comparison.root()->children.at(2).get(), ContentMethod::Binary);
    QTRY_COMPARE(comparison.root()->children.at(2)->status[0], ItemStatus::Error);
}

void TestSnapshots::contents_of_archives_and_filters()
{
    QVERIFY(writeArchive(place("data/z.zip"), {{"in/x.txt", "x"}}, ARCHIVE_FORMAT_ZIP));
    write("data/left-out.bak", "x");
    SnapshotRequest request;
    request.archiveContents = true;
    request.filters.emplace();
    request.filters->nameFilter = NameFilterLists::fromText(QStringLiteral("-*.bak"));
    QVERIFY(save(request).error.ok());
    QCOMPARE(operations::namesInFolder(place("data.ccss"), {}).value->names,
             (QStringList{"a.txt", "empty", "sub", "z.zip"}));
    QVERIFY(operations::lookAt(place("data.ccss/z.zip")).isRegular());
    QCOMPARE(operations::namesInFolder(place("data.ccss/z.zip/in"), {}).value->names, QStringList{"x.txt"});
}

void TestSnapshots::a_snapshot_cannot_be_changed()
{
    QVERIFY(save().error.ok());
    QVERIFY(!operations::copyItem(place("data.ccss/a.txt"), place("out.txt"), {}, {}, {}).ok());
    QVERIFY(!operations::copyItem(place("data/a.txt"), place("data.ccss/new.txt"), {}, {}, {}).ok());
    QVERIFY(!QFile::exists(place("out.txt")));
}

void TestSnapshots::a_cancelled_or_damaged_snapshot()
{
    JobToken token;
    token.cancel();
    SnapshotRequest request;
    request.folder = place("data");
    request.target = place("data.ccss");
    QCOMPARE(saveSnapshot(request, token, {}).error.kind, FileErrorKind::Cancelled);
    QVERIFY(!QFile::exists(place("data.ccss")));
    QVERIFY(save().error.ok());
    QFile file(place("data.ccss"));
    QVERIFY(file.resize(file.size() - 20));
    QVERIFY(!operations::namesInFolder(place("data.ccss"), {}).ok());
}

void TestSnapshots::a_snapshot_alone_is_compared_with_its_folder()
{
    QVERIFY(save().error.ok());
    const SessionRecord record = sessionForPaths({place("data.ccss")}, {});
    QCOMPARE(record.type, SessionType::FolderCompare);
    QCOMPARE(record.paths, (QStringList{place("data.ccss"), place("data")}));
}

QTEST_GUILESS_MAIN(TestSnapshots)
#include "test_snapshots.moc"
