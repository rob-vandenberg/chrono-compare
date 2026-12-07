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
#include "foldersync/sync_plan.h"
#include "operations/operation_engine.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_folder_sync.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Prompts and unreadable folders
// v0.0.13: Initial release

using namespace chrono_compare;
using namespace chrono_compare::folders;
using namespace chrono_compare::foldersync;

namespace {

// Nothing is ever asked in these tests; what fails is skipped.
class Silent : public operations::OperationListener
{
public:
    operations::Answer ask(const operations::Question&) override { return operations::Answer::Yes; }
    operations::ErrorAnswer askAfterError(const operations::FailedItem&) override
    {
        return operations::ErrorAnswer::Skip;
    }
};

} // namespace

class TestFolderSync : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void an_update_copies_newer_files_and_orphans_and_leaves_conflicts_alone();
    void a_mirror_makes_the_other_side_equal();
    void what_the_person_chose_goes_before_the_rules();
    void a_file_that_changed_since_the_preview_is_left_alone();
    void an_empty_folder_only_takes_part_when_asked_for();
    void a_prompt_becomes_what_the_person_decides();
    void a_folder_that_cannot_be_read_is_never_treated_as_empty();
    void the_settings_are_kept();

private:
    void write(const QString& name, const QByteArray& text, int minutes = 0);
    QByteArray read(const QString& name) const;
    bool exists(const QString& name) const { return QFileInfo::exists(m_folder->filePath(name)); }
    void compare();
    SyncPlan plan(SyncPreset preset, const SyncPlan::Options& more = {}) const;
    operations::OperationResult carryOut(const SyncPlan& plan) const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FolderComparison> m_comparison;
};

void TestFolderSync::write(const QString& name, const QByteArray& text, int minutes)
{
    const QFileInfo info(m_folder->filePath(name));
    QVERIFY(QDir().mkpath(info.absolutePath()));
    QFile file(info.filePath());
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
    file.flush();
    QVERIFY(file.setFileTime(QDateTime(QDate(2026, 11, 25), QTime(3, 0)).addSecs(60 * minutes),
                             QFileDevice::FileModificationTime));
}

QByteArray TestFolderSync::read(const QString& name) const
{
    QFile file(m_folder->filePath(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void TestFolderSync::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    write(QStringLiteral("left/sub/newer.txt"), "new text", 5);
    write(QStringLiteral("right/sub/newer.txt"), "old");
    write(QStringLiteral("left/older.txt"), "old");
    write(QStringLiteral("right/older.txt"), "new text", 5);
    write(QStringLiteral("left/conflict.txt"), "left side");
    write(QStringLiteral("right/conflict.txt"), "right");
    write(QStringLiteral("left/same.txt"), "same");
    write(QStringLiteral("right/same.txt"), "same");
    write(QStringLiteral("left/added/deep/file.txt"), "left only");
    write(QStringLiteral("right/extra/file.txt"), "right only");
}

void TestFolderSync::compare()
{
    FolderSettings settings;
    settings.handling.scanTopLevelOrphans = true;
    m_comparison = std::make_unique<FolderComparison>(FolderComparison::Kind::Compare);
    m_comparison->start(std::make_shared<LocalFolderSource>(m_folder->filePath(QStringLiteral("left"))),
                        std::make_shared<LocalFolderSource>(m_folder->filePath(QStringLiteral("right"))), nullptr,
                        settings);
    QTRY_VERIFY(!m_comparison->isScanning() && m_comparison->root()->scanState == ScanState::Scanned);
}

SyncPlan TestFolderSync::plan(SyncPreset preset, const SyncPlan::Options& more) const
{
    SyncPlan::Options options = more;
    options.rules = rulesOf(preset);
    options.leftFolder = m_folder->filePath(QStringLiteral("left"));
    options.rightFolder = m_folder->filePath(QStringLiteral("right"));
    SyncPlan plan(options);
    plan.addContents(*m_comparison->root());
    return plan;
}

operations::OperationResult TestFolderSync::carryOut(const SyncPlan& plan) const
{
    operations::OperationRequest request;
    request.actions = plan.actions();
    request.useTrash = false;
    request.isSynchronization = true;
    Silent listener;
    return operations::OperationEngine(request, listener, {}).run();
}

void TestFolderSync::an_update_copies_newer_files_and_orphans_and_leaves_conflicts_alone()
{
    compare();
    const SyncPlan update = plan(SyncPreset::UpdateBoth);
    QCOMPARE(update.totals().copiesToRight, 2U);
    QCOMPARE(update.totals().copiesToLeft, 2U);
    QCOMPARE(update.totals().prompts, 1U);
    QCOMPARE(update.totals().deletesLeft + update.totals().deletesRight, 0U);
    QCOMPARE(carryOut(update).failed, 0);
    QCOMPARE(read(QStringLiteral("right/sub/newer.txt")), QByteArray("new text"));
    QCOMPARE(read(QStringLiteral("left/older.txt")), QByteArray("new text"));
    QCOMPARE(read(QStringLiteral("right/added/deep/file.txt")), QByteArray("left only"));
    QCOMPARE(read(QStringLiteral("left/extra/file.txt")), QByteArray("right only"));
    QCOMPARE(read(QStringLiteral("left/conflict.txt")), QByteArray("left side"));
    QCOMPARE(read(QStringLiteral("right/conflict.txt")), QByteArray("right"));
    compare();
    QVERIFY(plan(SyncPreset::UpdateBoth).totals().doesNothing());
}

void TestFolderSync::a_mirror_makes_the_other_side_equal()
{
    compare();
    QCOMPARE(carryOut(plan(SyncPreset::MirrorToRight)).failed, 0);
    QVERIFY(!exists(QStringLiteral("right/extra")));
    QCOMPARE(read(QStringLiteral("right/older.txt")), QByteArray("old"));
    QCOMPARE(read(QStringLiteral("right/conflict.txt")), QByteArray("left side"));
    QCOMPARE(read(QStringLiteral("left/older.txt")), QByteArray("old"));
    QVERIFY(!exists(QStringLiteral("left/extra")));
}

void TestFolderSync::what_the_person_chose_goes_before_the_rules()
{
    compare();
    SyncPlan::Options options;
    options.chosen = [](const FolderNode& node) -> std::optional<SyncAction> {
        const QString name = node.anyEntry().name;
        if (name == QLatin1String("conflict.txt")) {
            return SyncAction::CopyToLeft;
        }
        return name == QLatin1String("older.txt") ? std::optional(SyncAction::LeaveAlone) : std::nullopt;
    };
    const SyncPlan update = plan(SyncPreset::UpdateBoth, options);
    QCOMPARE(update.totals().prompts, 0U);
    carryOut(update);
    QCOMPARE(read(QStringLiteral("left/conflict.txt")), QByteArray("right"));
    QCOMPARE(read(QStringLiteral("left/older.txt")), QByteArray("old"));
}

void TestFolderSync::a_file_that_changed_since_the_preview_is_left_alone()
{
    compare();
    const SyncPlan mirror = plan(SyncPreset::MirrorToRight);
    write(QStringLiteral("right/conflict.txt"), "edited meanwhile", 9);
    write(QStringLiteral("right/extra/file.txt"), "edited meanwhile", 9);
    write(QStringLiteral("right/added/deep/file.txt"), "made meanwhile", 9);
    QCOMPARE(carryOut(mirror).failed, 3);
    QCOMPARE(read(QStringLiteral("right/conflict.txt")), QByteArray("edited meanwhile"));
    QCOMPARE(read(QStringLiteral("right/extra/file.txt")), QByteArray("edited meanwhile"));
    QCOMPARE(read(QStringLiteral("right/added/deep/file.txt")), QByteArray("made meanwhile"));
}

void TestFolderSync::an_empty_folder_only_takes_part_when_asked_for()
{
    QVERIFY(QDir().mkpath(m_folder->filePath(QStringLiteral("left/empty"))));
    compare();
    SyncPlan::Options without;
    without.syncEmptyFolders = false;
    carryOut(plan(SyncPreset::UpdateRight, without));
    QVERIFY(!exists(QStringLiteral("right/empty")));
    QVERIFY(exists(QStringLiteral("right/added/deep")));
    compare();
    carryOut(plan(SyncPreset::UpdateRight));
    QVERIFY(exists(QStringLiteral("right/empty")));
}

void TestFolderSync::a_prompt_becomes_what_the_person_decides()
{
    compare();
    const SyncPlan update = plan(SyncPreset::UpdateBoth);
    QCOMPARE(update.prompts().size(), 1);
    operations::OperationRequest request;
    request.actions = actionsFor(update.prompts().first(), SyncAction::CopyToRight);
    Silent listener;
    QCOMPARE(operations::OperationEngine(request, listener, {}).run().failed, 0);
    QCOMPARE(read(QStringLiteral("right/conflict.txt")), QByteArray("left side"));
}

void TestFolderSync::a_folder_that_cannot_be_read_is_never_treated_as_empty()
{
    const QString locked = m_folder->filePath(QStringLiteral("right/extra"));
    QVERIFY(QFile::setPermissions(locked, {}));
    if (QDir(locked).isReadable()) {
        QFile::setPermissions(locked, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QSKIP("This user may read everything.");
    }
    compare();
    const SyncPlan mirror = plan(SyncPreset::MirrorToRight);
    QCOMPARE(mirror.leftAlone(), QStringList{locked});
    carryOut(mirror);
    QVERIFY(QFile::setPermissions(locked, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    QVERIFY(exists(QStringLiteral("right/extra/file.txt")));
}

void TestFolderSync::the_settings_are_kept()
{
    SyncSettings settings;
    settings.rules = rulesOf(SyncPreset::MirrorToLeft);
    settings.rules.same = SyncAction::DeleteBoth;
    settings.syncEmptyFolders = false;
    settings.useTrash = true;
    QCOMPARE(SyncSettings::fromJson(settings.toJson()), settings);
    QCOMPARE(presetOf(settings.rules), SyncPreset::Custom);
}

QTEST_GUILESS_MAIN(TestFolderSync)
#include "test_folder_sync.moc"
