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

#include "folders/folder_comparison.h"
#include "folders/local_folder_source.h"
#include "foldermerge/merge_plan.h"
#include "foldermerge/text_file_merge.h"
#include "formats/file_format_library.h"
#include "operations/operation_engine.h"
#include "textcompare/text_rules_comparer.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_folder_merge.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

using namespace chrono_compare;
using namespace chrono_compare::folders;
using namespace chrono_compare::foldermerge;

namespace {

class Listener : public operations::OperationListener
{
public:
    operations::Answer ask(const operations::Question&) override
    {
        ++asked;
        return answer;
    }
    operations::ErrorAnswer askAfterError(const operations::FailedItem&) override
    {
        return operations::ErrorAnswer::Skip;
    }

    operations::Answer answer = operations::Answer::Yes;
    int asked = 0;
};

} // namespace

class TestFolderMerge : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void a_merge_takes_the_changes_of_both_sides_to_the_output();
    void a_merge_to_the_left_only_changes_what_is_needed();
    void nothing_in_the_output_is_replaced_without_being_asked();
    void texts_changed_in_different_places_are_put_together();
    void the_settings_are_kept();

private:
    void write(const QString& name, const QByteArray& text, int minutes = 0);
    QByteArray read(const QString& name) const;
    QString path(const QString& name) const { return m_folder->filePath(name); }
    bool exists(const QString& name) const { return QFileInfo::exists(path(name)); }
    void compare();
    MergePlan plan(MergeTarget target) const;
    operations::OperationResult carryOut(const MergePlan& plan, Listener& listener) const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FolderComparison> m_comparison;
};

void TestFolderMerge::write(const QString& name, const QByteArray& text, int minutes)
{
    const QFileInfo info(path(name));
    QVERIFY(QDir().mkpath(info.absolutePath()));
    QFile file(info.filePath());
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
    file.flush();
    QVERIFY(file.setFileTime(QDateTime(QDate(2026, 11, 25), QTime(3, 0)).addSecs(60 * minutes),
                             QFileDevice::FileModificationTime));
}

QByteArray TestFolderMerge::read(const QString& name) const
{
    QFile file(path(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void TestFolderMerge::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    const auto everywhere = [this](const QString& name, const QByteArray& text) {
        for (const char* side : {"left/", "center/", "right/"}) {
            write(QLatin1String(side) + name, text);
        }
    };
    everywhere(QStringLiteral("same.txt"), "same");
    everywhere(QStringLiteral("sub/left-changed.txt"), "old");
    write(QStringLiteral("left/sub/left-changed.txt"), "left new", 5);
    everywhere(QStringLiteral("right-changed.txt"), "old");
    write(QStringLiteral("right/right-changed.txt"), "right new", 5);
    everywhere(QStringLiteral("right-deleted.txt"), "old");
    QVERIFY(QFile::remove(path(QStringLiteral("right/right-deleted.txt"))));
    write(QStringLiteral("left/left-added.txt"), "added");
    everywhere(QStringLiteral("conflict.txt"), "one\n");
    write(QStringLiteral("left/conflict.txt"), "left one\n", 5);
    write(QStringLiteral("right/conflict.txt"), "right 1\n", 6);
    everywhere(QStringLiteral("both.txt"), "1\n2\n3\n4\n5\n6\n7\n8\n9\n");
    write(QStringLiteral("left/both.txt"), "one\n2\n3\n4\n5\n6\n7\n8\n9\n", 5);
    write(QStringLiteral("right/both.txt"), "1\n2\n3\n4\n5\n6\n7\n8\nnine\n", 6);
    QVERIFY(QDir().mkpath(path(QStringLiteral("out"))));
}

void TestFolderMerge::compare()
{
    FolderSettings settings;
    settings.handling.scanTopLevelOrphans = true;
    settings.comparison.compareContents = true;
    m_comparison = std::make_unique<FolderComparison>(FolderComparison::Kind::Merge);
    m_comparison->setRulesComparer(
        makeTextRulesComparer([] { return FileFormatLibrary::instance().finderWhenLoaded(); }));
    m_comparison->start(std::make_shared<LocalFolderSource>(path(QStringLiteral("left"))),
                        std::make_shared<LocalFolderSource>(path(QStringLiteral("right"))),
                        std::make_shared<LocalFolderSource>(path(QStringLiteral("center"))), settings);
    QTRY_VERIFY(!m_comparison->isScanning() && m_comparison->root()->scanState == ScanState::Scanned
                && m_comparison->comparisonsLeft() == 0);
}

MergePlan TestFolderMerge::plan(MergeTarget target) const
{
    MergePlan::Options options;
    options.target = target;
    options.baseFolders = {path(QStringLiteral("left")), path(QStringLiteral("right")),
                           path(QStringLiteral("center"))};
    options.output = path(target == MergeTarget::Left ? QStringLiteral("left") : QStringLiteral("out"));
    MergePlan plan(options);
    for (const auto& child : m_comparison->root()->children) {
        plan.addMerge(*child);
    }
    return plan;
}

operations::OperationResult TestFolderMerge::carryOut(const MergePlan& plan, Listener& listener) const
{
    operations::OperationRequest request;
    request.actions = plan.actions();
    request.useTrash = false;
    return operations::OperationEngine(request, listener, {}).run();
}

void TestFolderMerge::a_merge_takes_the_changes_of_both_sides_to_the_output()
{
    compare();
    const MergePlan merge = plan(MergeTarget::Other);
    QCOMPARE(merge.totals().conflicts, 1U);
    QCOMPARE(merge.totals().automatic, 1U);
    QCOMPARE(merge.conflicts(), QStringList{QStringLiteral("conflict.txt")});
    Listener listener;
    QCOMPARE(carryOut(merge, listener).failed, 0);
    QCOMPARE(listener.asked, 0);
    QCOMPARE(read(QStringLiteral("out/same.txt")), QByteArray("same"));
    QCOMPARE(read(QStringLiteral("out/sub/left-changed.txt")), QByteArray("left new"));
    QCOMPARE(read(QStringLiteral("out/right-changed.txt")), QByteArray("right new"));
    QCOMPARE(read(QStringLiteral("out/left-added.txt")), QByteArray("added"));
    QVERIFY(!exists(QStringLiteral("out/right-deleted.txt")));
    QVERIFY(!exists(QStringLiteral("out/conflict.txt")));
}

void TestFolderMerge::a_merge_to_the_left_only_changes_what_is_needed()
{
    compare();
    const MergePlan merge = plan(MergeTarget::Left);
    QCOMPARE(merge.totals().copies, 1U);
    QCOMPARE(merge.totals().deletes, 1U);
    Listener listener;
    QCOMPARE(carryOut(merge, listener).failed, 0);
    QCOMPARE(read(QStringLiteral("left/right-changed.txt")), QByteArray("right new"));
    QVERIFY(!exists(QStringLiteral("left/right-deleted.txt")));
    QCOMPARE(read(QStringLiteral("left/sub/left-changed.txt")), QByteArray("left new"));
    QCOMPARE(read(QStringLiteral("left/conflict.txt")), QByteArray("left one\n"));
}

void TestFolderMerge::nothing_in_the_output_is_replaced_without_being_asked()
{
    write(QStringLiteral("out/same.txt"), "precious");
    write(QStringLiteral("out/mine.txt"), "precious");
    compare();
    Listener listener;
    listener.answer = operations::Answer::No;
    carryOut(plan(MergeTarget::Other), listener);
    QCOMPARE(listener.asked, 1);
    QCOMPARE(read(QStringLiteral("out/same.txt")), QByteArray("precious"));
    QCOMPARE(read(QStringLiteral("out/mine.txt")), QByteArray("precious"));
}

void TestFolderMerge::texts_changed_in_different_places_are_put_together()
{
    const auto formats = FileFormatLibrary::instance().finder();
    const auto merge = [this, &formats](const QString& name) {
        return mergeTextFiles({path(QStringLiteral("left/") + name), path(QStringLiteral("center/") + name),
                               path(QStringLiteral("right/") + name), path(QStringLiteral("out/") + name)},
                              *formats, [] { return false; });
    };
    QVERIFY(merge(QStringLiteral("both.txt")).ok());
    QCOMPARE(read(QStringLiteral("out/both.txt")), QByteArray("one\n2\n3\n4\n5\n6\n7\n8\nnine\n"));
    QVERIFY(!merge(QStringLiteral("conflict.txt")).ok());
    QVERIFY(!exists(QStringLiteral("out/conflict.txt")));
}

void TestFolderMerge::the_settings_are_kept()
{
    foldermerge::MergeSettings settings;
    settings.target = MergeTarget::Right;
    settings.showCenter = false;
    QCOMPARE(foldermerge::MergeSettings::fromJson(settings.toJson()), settings);
}

QTEST_GUILESS_MAIN(TestFolderMerge)
#include "test_folder_merge.moc"
