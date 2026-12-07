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
#include "folders/folder_view.h"
#include "folders/local_folder_source.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

// --- Version ------------------------------------------------------------
// test_folder_comparison.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

using namespace chrono_compare::folders;

class TestFolderComparison : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void the_tree_shows_what_is_the_same_newer_and_orphan();
    void the_display_filters_and_structure_options_show_what_they_say();
    void contents_override_the_quick_tests();
    void unimportant_differences_can_be_ignored();
    void an_unreadable_folder_fails_only_itself();
    void an_unreadable_file_fails_only_itself();
    void a_link_that_leads_back_is_not_followed_forever();
    void a_folder_is_scanned_when_it_is_opened();
    void a_refresh_keeps_results_and_finds_changes();
    void other_filters_exclude_by_size_and_text();
    void the_folder_structure_can_be_ignored();
    void comparing_can_be_paused_and_stopped();
    void a_merge_tells_changes_from_conflicts();

private:
    void write(const QString &path, const QByteArray &text, int secondsLater = 0);
    std::shared_ptr<FolderSource> source(const QString &name) const;
    void startAndWait(FolderComparison *comparison, const FolderSettings &settings = {});
    static void wait(FolderComparison *comparison);
    static const FolderNode *find(const FolderNode *folder, const QString &name);
    static ItemStatus status(const FolderComparison &comparison, const QString &path);
    static QStringList shown(const FolderNode &folder, const ViewSettings &view);

    std::unique_ptr<QTemporaryDir> folder_;
};

namespace {

// Stands for the rules of the file formats: everything in small letters is unimportant.
class LetterCaseRules : public RulesComparer
{
public:
    ContentOutcome compare(const ContentFile &first, const ContentFile &second, const JobToken &) const override
    {
        QString error;
        const QByteArray left = first.source->open(first.path, &error)->readAll();
        const QByteArray right = second.source->open(second.path, &error)->readAll();
        const bool onlyCase = left.toLower() == right.toLower();
        return {onlyCase ? ContentResult::Unimportant : ContentResult::Important, {}, {}, {}};
    }
};

} // namespace

void TestFolderComparison::init()
{
    folder_ = std::make_unique<QTemporaryDir>();
    for (const char *name : {"left", "right", "center"})
        QDir(folder_->path()).mkdir(QLatin1String(name));
}

void TestFolderComparison::write(const QString &path, const QByteArray &text, int secondsLater)
{
    const QString full = folder_->filePath(path);
    QDir().mkpath(QFileInfo(full).path());
    QFile file(full);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
    file.flush();
    const QDateTime moment(QDate(2026, 1, 1), QTime(12, 0), QTimeZone::UTC);
    QVERIFY(file.setFileTime(moment.addSecs(secondsLater), QFileDevice::FileModificationTime));
}

std::shared_ptr<FolderSource> TestFolderComparison::source(const QString &name) const
{
    return std::make_shared<LocalFolderSource>(folder_->filePath(name));
}

void TestFolderComparison::wait(FolderComparison *comparison)
{
    QTRY_VERIFY(!comparison->isScanning() && comparison->comparisonsLeft() == 0);
}

void TestFolderComparison::startAndWait(FolderComparison *comparison, const FolderSettings &settings)
{
    comparison->start(source(QStringLiteral("left")), source(QStringLiteral("right")), nullptr, settings);
    wait(comparison);
}

const FolderNode *TestFolderComparison::find(const FolderNode *folder, const QString &name)
{
    for (const auto &child : folder->children) {
        if (child->anyEntry().name == name)
            return child.get();
    }
    return nullptr;
}

ItemStatus TestFolderComparison::status(const FolderComparison &comparison, const QString &path)
{
    const FolderNode *node = comparison.root();
    const QStringList parts = path.split(QLatin1Char('/'));
    for (const QString &part : parts)
        node = node ? find(node, part) : nullptr;
    return node ? node->status[0] : ItemStatus::Unknown;
}

QStringList TestFolderComparison::shown(const FolderNode &folder, const ViewSettings &view)
{
    QStringList names;
    for (const FolderNode *node : shownChildren(folder, view))
        names.append(node->anyEntry().name);
    return names;
}

void TestFolderComparison::the_tree_shows_what_is_the_same_newer_and_orphan()
{
    write(QStringLiteral("left/same.txt"), "one");
    write(QStringLiteral("right/same.txt"), "one");
    write(QStringLiteral("left/newer.txt"), "new", 60);
    write(QStringLiteral("right/newer.txt"), "old");
    write(QStringLiteral("left/size.txt"), "1234");
    write(QStringLiteral("right/size.txt"), "12");
    write(QStringLiteral("left/sub/a.txt"), "a");
    write(QStringLiteral("right/sub/a.txt"), "a", 60);
    write(QStringLiteral("right/sub/only.txt"), "only");
    write(QStringLiteral("left/orphan/x.txt"), "x");
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison);
    QCOMPARE(status(comparison, QStringLiteral("same.txt")), ItemStatus::Same);
    QCOMPARE(status(comparison, QStringLiteral("newer.txt")), ItemStatus::LeftNewer);
    QCOMPARE(status(comparison, QStringLiteral("size.txt")), ItemStatus::Different);
    QCOMPARE(status(comparison, QStringLiteral("sub/a.txt")), ItemStatus::RightNewer);
    QCOMPARE(status(comparison, QStringLiteral("orphan")), ItemStatus::LeftOrphan);

    const FolderNode *sub = find(comparison.root(), QStringLiteral("sub"));
    const FolderColors left = folderColors(*sub, Side::Left, {});
    const FolderColors right = folderColors(*sub, Side::Right, {});
    QVERIFY(left.older && !left.newerOrDifferent && !left.orphan);
    QVERIFY(right.newerOrDifferent && right.orphan && !right.older);
    QCOMPARE(sub->summary->bytes[index(Side::Right)], 5);
    QVERIFY(sub->summary->sizeIsKnown(Side::Right));

    const FolderNode *orphan = find(comparison.root(), QStringLiteral("orphan"));
    QCOMPARE(orphan->scanState, ScanState::NotScanned);
    QVERIFY(!comparison.root()->summary->sizeIsKnown(Side::Left));
    const FolderStatistics numbers = statistics(*comparison.root(), {});
    QCOMPARE(numbers.sides[0].files, 4U);
    QCOMPARE(numbers.sides[0].folders, 2U);
    QVERIFY(!numbers.isWhole);
}

void TestFolderComparison::the_display_filters_and_structure_options_show_what_they_say()
{
    write(QStringLiteral("left/same/s.txt"), "s");
    write(QStringLiteral("right/same/s.txt"), "s");
    write(QStringLiteral("left/diff/d.txt"), "d", 60);
    write(QStringLiteral("right/diff/d.txt"), "d");
    write(QStringLiteral("left/B.txt"), "b");
    write(QStringLiteral("left/a.txt"), "a");
    write(QStringLiteral("right/z.txt"), "z");
    QDir(folder_->path()).mkdir(QStringLiteral("left/empty"));
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison);
    const FolderNode &root = *comparison.root();
    ViewSettings view;
    const auto names = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
    QCOMPARE(shown(root, view), names("diff empty same a.txt B.txt z.txt"));
    view.statuses = statusesOf(DisplayFilter::Differences);
    QCOMPARE(shown(root, view), names("diff empty a.txt B.txt z.txt"));
    view.statuses = statusesOf(DisplayFilter::LeftNewerAndOrphans);
    QCOMPARE(shown(root, view), names("diff empty a.txt B.txt"));
    view.statuses = statusesOf(DisplayFilter::Same);
    QCOMPARE(shown(root, view), names("same"));
    view.structure = FolderStructure::AlwaysShowFolders;
    QCOMPARE(shown(root, view), names("diff empty same"));
    view.statuses = StatusSet::all();
    view.sort.descending = true;
    QCOMPARE(shown(root, view), names("same empty diff z.txt B.txt a.txt"));

    FolderSettings settings;
    settings.view.structure = FolderStructure::OnlyFiles;
    comparison.setSettings(settings);
    wait(&comparison);
    QCOMPARE(shown(root, settings.view), names("diff same a.txt B.txt z.txt"));
}

void TestFolderComparison::contents_override_the_quick_tests()
{
    write(QStringLiteral("left/copied.txt"), "same text", 60);
    write(QStringLiteral("right/copied.txt"), "same text");
    write(QStringLiteral("left/edited.txt"), "aaaa");
    write(QStringLiteral("right/edited.txt"), "bbbb");
    FolderSettings settings;
    settings.comparison.compareContents = true;
    for (const ContentMethod method : {ContentMethod::Binary, ContentMethod::Crc}) {
        settings.comparison.contentMethod = method;
        FolderComparison comparison(FolderComparison::Kind::Compare);
        startAndWait(&comparison, settings);
        QCOMPARE(status(comparison, QStringLiteral("copied.txt")), ItemStatus::Same);
        QCOMPARE(status(comparison, QStringLiteral("edited.txt")), ItemStatus::Different);
        settings.comparison.overrideQuickTests = false;
        comparison.setSettings(settings);
        wait(&comparison);
        QCOMPARE(status(comparison, QStringLiteral("copied.txt")), ItemStatus::LeftNewer);
        settings.comparison.overrideQuickTests = true;
    }
    QCOMPARE(updatedCrc(0, "123456789", 9), 0xCBF43926U);
}

void TestFolderComparison::unimportant_differences_can_be_ignored()
{
    write(QStringLiteral("left/a.txt"), "Text");
    write(QStringLiteral("right/a.txt"), "text");
    FolderComparison comparison(FolderComparison::Kind::Compare);
    comparison.setRulesComparer(std::make_shared<LetterCaseRules>());
    startAndWait(&comparison);
    QCOMPARE(status(comparison, QStringLiteral("a.txt")), ItemStatus::Same);
    comparison.compareContents(comparison.root(), ContentMethod::Rules);
    wait(&comparison);
    ViewSettings view;
    view.statuses = statusesOf(DisplayFilter::Differences);
    QCOMPARE(shown(*comparison.root(), view).size(), 1);
    view.ignoreUnimportant = true;
    QVERIFY(shown(*comparison.root(), view).isEmpty());
}

void TestFolderComparison::an_unreadable_folder_fails_only_itself()
{
    if (::geteuid() == 0)
        QSKIP("The administrator may read everything");
    write(QStringLiteral("left/closed/a.txt"), "a");
    write(QStringLiteral("right/closed/a.txt"), "a");
    write(QStringLiteral("left/open.txt"), "o");
    write(QStringLiteral("right/open.txt"), "o");
    const QString closed = folder_->filePath(QStringLiteral("left/closed"));
    QVERIFY(QFile::setPermissions(closed, {}));
    FolderComparison comparison(FolderComparison::Kind::Compare);
    const QSignalSpy messages(&comparison, &FolderComparison::message);
    startAndWait(&comparison);
    QFile::setPermissions(closed, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QCOMPARE(status(comparison, QStringLiteral("open.txt")), ItemStatus::Same);
    const FolderNode *node = find(comparison.root(), QStringLiteral("closed"));
    QCOMPARE(node->scanState, ScanState::Failed);
    // The file on the side that could be read must not pass for an orphan.
    QVERIFY(node->children.empty());
    QVERIFY(folderColors(*node, Side::Left, {}).error);
    QCOMPARE(messages.size(), 1);

    comparison.refresh(node);
    wait(&comparison);
    QCOMPARE(status(comparison, QStringLiteral("closed/a.txt")), ItemStatus::Same);
}

void TestFolderComparison::an_unreadable_file_fails_only_itself()
{
    if (::geteuid() == 0)
        QSKIP("The administrator may read everything");
    for (const char *name : {"left/a.txt", "right/a.txt", "left/b.txt", "right/b.txt"})
        write(QLatin1String(name), "text");
    QVERIFY(QFile::setPermissions(folder_->filePath(QStringLiteral("right/a.txt")), {}));
    FolderSettings settings;
    settings.comparison.compareContents = true;
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison, settings);
    QCOMPARE(status(comparison, QStringLiteral("a.txt")), ItemStatus::Error);
    QCOMPARE(status(comparison, QStringLiteral("b.txt")), ItemStatus::Same);
    QCOMPARE(comparison.root()->summary->errors, 1U);
}

void TestFolderComparison::a_link_that_leads_back_is_not_followed_forever()
{
    write(QStringLiteral("left/sub/a.txt"), "a");
    write(QStringLiteral("right/sub/a.txt"), "a");
    QVERIFY(QFile::link(folder_->filePath(QStringLiteral("left")), folder_->filePath(QStringLiteral("left/sub/up"))));
    FolderSettings settings;
    settings.handling.scanTopLevelOrphans = true;
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison, settings);
    const FolderNode *link = find(find(comparison.root(), QStringLiteral("sub")), QStringLiteral("up"));
    QVERIFY(!link->isFolder); // not followed, it is the link itself
    QCOMPARE(link->status[0], ItemStatus::LeftOrphan);

    settings.handling.followLinks = true;
    comparison.setSettings(settings);
    wait(&comparison);
    link = find(find(comparison.root(), QStringLiteral("sub")), QStringLiteral("up"));
    QVERIFY(link->isFolder && link->isLoop);
    QCOMPARE(link->scanState, ScanState::Failed);
}

void TestFolderComparison::a_folder_is_scanned_when_it_is_opened()
{
    write(QStringLiteral("left/sub/deep/a.txt"), "a");
    write(QStringLiteral("right/sub/deep/a.txt"), "a");
    FolderSettings settings;
    settings.handling.scanInBackground = false;
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison, settings);
    const FolderNode *sub = find(comparison.root(), QStringLiteral("sub"));
    QVERIFY(folderColors(*sub, Side::Left, {}).notScanned);
    comparison.scan(sub);
    wait(&comparison);
    const FolderNode *deep = find(sub, QStringLiteral("deep"));
    QCOMPARE(deep->scanState, ScanState::NotScanned);
    comparison.scanWithSubfolders(comparison.root());
    wait(&comparison);
    QCOMPARE(deep->scanState, ScanState::Scanned);
    QVERIFY(statistics(*comparison.root(), {}).isWhole);
}

void TestFolderComparison::a_refresh_keeps_results_and_finds_changes()
{
    for (const char *name : {"left/sub/a.txt", "right/sub/a.txt", "left/sub/b.txt", "right/sub/b.txt"})
        write(QLatin1String(name), "text");
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison);
    comparison.compareContents(comparison.root(), ContentMethod::Binary);
    wait(&comparison);
    const FolderNode *sub = find(comparison.root(), QStringLiteral("sub"));
    const FolderNode *a = find(sub, QStringLiteral("a.txt"));
    QCOMPARE(a->contents[0], ContentResult::BinarySame);

    write(QStringLiteral("left/sub/b.txt"), "changed", 60);
    QVERIFY(QFile::remove(folder_->filePath(QStringLiteral("right/sub/a.txt"))));
    write(QStringLiteral("right/sub/a.txt"), "TEXT");
    write(QStringLiteral("left/sub/new.txt"), "new");
    comparison.refreshAll();
    wait(&comparison);
    QCOMPARE(find(comparison.root(), QStringLiteral("sub")), sub);
    QCOMPARE(find(sub, QStringLiteral("a.txt")), a);
    QCOMPARE(a->contents[0], ContentResult::NotCompared); // another file took its place
    QCOMPARE(status(comparison, QStringLiteral("sub/b.txt")), ItemStatus::LeftNewer);
    QCOMPARE(status(comparison, QStringLiteral("sub/new.txt")), ItemStatus::LeftOrphan);
    QCOMPARE(comparison.root()->summary->fileCount[0], 3U);
}

void TestFolderComparison::other_filters_exclude_by_size_and_text()
{
    write(QStringLiteral("left/big.txt"), QByteArray(2000, 'x'));
    write(QStringLiteral("left/generated.txt"), "// GENERATED\ncode");
    write(QStringLiteral("right/generated.txt"), "by hand");
    write(QStringLiteral("left/plain.txt"), "code");
    FolderSettings settings;
    OtherFilter size;
    size.kind = OtherFilter::Kind::LargerThan;
    size.bytes = 1000;
    OtherFilter text;
    text.kind = OtherFilter::Kind::Containing;
    text.text = QStringLiteral("generated");
    settings.otherFilters = {size, text};
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison, settings);
    QCOMPARE(shown(*comparison.root(), {}), (QStringList{QStringLiteral("generated.txt"), QStringLiteral("plain.txt")}));
    const FolderNode *generated = find(comparison.root(), QStringLiteral("generated.txt"));
    QVERIFY(generated->isExcludedOnlyOn(Side::Left) && !generated->isExcludedOnlyOn(Side::Right));
    QCOMPARE(comparison.root()->summary->excludedFiles, 1U);
    ViewSettings suppressed;
    suppressed.suppressFilters = true;
    QCOMPARE(shown(*comparison.root(), suppressed).size(), 3);
}

void TestFolderComparison::the_folder_structure_can_be_ignored()
{
    write(QStringLiteral("left/old/a.txt"), "a");
    write(QStringLiteral("right/new/a.txt"), "a");
    write(QStringLiteral("right/b.txt"), "b");
    FolderSettings settings;
    settings.view.structure = FolderStructure::IgnoreStructure;
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison, settings);
    QCOMPARE(status(comparison, QStringLiteral("a.txt")), ItemStatus::Same);
    QCOMPARE(status(comparison, QStringLiteral("b.txt")), ItemStatus::RightOrphan);
    const FolderNode *a = find(comparison.root(), QStringLiteral("a.txt"));
    QCOMPARE(a->path(Side::Left), QStringLiteral("old/a.txt"));
    QCOMPARE(a->path(Side::Right), QStringLiteral("new/a.txt"));
}

void TestFolderComparison::comparing_can_be_paused_and_stopped()
{
    for (const char *name : {"left/a.txt", "right/a.txt", "left/b.txt", "right/b.txt"})
        write(QLatin1String(name), "text");
    FolderComparison comparison(FolderComparison::Kind::Compare);
    startAndWait(&comparison);
    comparison.setComparingPaused(true);
    comparison.compareContents(comparison.root(), ContentMethod::Binary);
    QCOMPARE(comparison.comparisonsLeft(), 2);
    comparison.setComparingPaused(false);
    wait(&comparison);
    QCOMPARE(find(comparison.root(), QStringLiteral("a.txt"))->contents[0], ContentResult::BinarySame);
    comparison.compareContents(comparison.root(), ContentMethod::Binary);
    comparison.stop();
    QCOMPARE(comparison.comparisonsLeft(), 0);
}

void TestFolderComparison::a_merge_tells_changes_from_conflicts()
{
    const auto put = [this](const QString &name, const char *left, const char *right, const char *center) {
        if (left)
            write(QStringLiteral("left/") + name, left);
        if (right)
            write(QStringLiteral("right/") + name, right);
        if (center)
            write(QStringLiteral("center/") + name, center);
    };
    put(QStringLiteral("unchanged"), "a", "a", "a");
    put(QStringLiteral("left-change"), "bb", "a", "a");
    put(QStringLiteral("right-add"), nullptr, "a", nullptr);
    put(QStringLiteral("left-delete"), nullptr, "a", "a");
    put(QStringLiteral("same-change"), "bb", "bb", "a");
    put(QStringLiteral("conflict"), "bb", "ccc", "a");
    put(QStringLiteral("delete-change"), nullptr, "ccc", "a");
    put(QStringLiteral("sub/right-change"), "a", "ccc", "a");
    FolderComparison comparison(FolderComparison::Kind::Merge);
    comparison.start(source(QStringLiteral("left")), source(QStringLiteral("right")), source(QStringLiteral("center")),
                     {});
    wait(&comparison);
    QCOMPARE(status(comparison, QStringLiteral("unchanged")), ItemStatus::Unchanged);
    QCOMPARE(status(comparison, QStringLiteral("left-change")), ItemStatus::LeftChange);
    QCOMPARE(status(comparison, QStringLiteral("right-add")), ItemStatus::RightAdd);
    QCOMPARE(status(comparison, QStringLiteral("left-delete")), ItemStatus::LeftDelete);
    QCOMPARE(status(comparison, QStringLiteral("same-change")), ItemStatus::SameChange);
    QCOMPARE(status(comparison, QStringLiteral("conflict")), ItemStatus::Conflict);
    QCOMPARE(status(comparison, QStringLiteral("delete-change")), ItemStatus::Conflict);
    QCOMPARE(status(comparison, QStringLiteral("sub/right-change")), ItemStatus::RightChange);
    ViewSettings view;
    view.statuses = statusesOf(MergeDisplayFilter::RightChanges);
    QCOMPARE(shown(*comparison.root(), view), (QStringList{QStringLiteral("sub"), QStringLiteral("right-add")}));
}

QTEST_GUILESS_MAIN(TestFolderComparison)
#include "test_folder_comparison.moc"
