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

#include "folders/folder_settings.h"
#include "folders/name_alignment.h"
#include "folders/name_filter.h"
#include "folders/quick_tests.h"

#include <QJsonDocument>
#include <QTest>

// --- Version ------------------------------------------------------------
// test_folder_rules.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

using namespace chrono_compare::folders;

class TestFolderRules : public QObject
{
    Q_OBJECT

private slots:
    void file_masks_match_as_documented();
    void the_filters_edit_includes_and_excludes();
    void an_included_folder_brings_its_subfolders();
    void timestamps_follow_tolerance_and_hour_settings();
    void names_line_up();
    void alignment_overrides_line_up_different_names();
    void settings_survive_a_saved_session();
};

namespace {

std::vector<FolderEntry> files(const QStringList &names)
{
    std::vector<FolderEntry> entries;
    for (const QString &name : names) {
        FolderEntry entry;
        entry.name = name;
        entries.push_back(entry);
    }
    return entries;
}

QStringList aligned(const QStringList &left, const QStringList &right, const ComparisonSettings &settings,
                    const QList<AlignmentOverride> &overrides)
{
    const std::vector<FolderEntry> leftEntries = files(left);
    const std::vector<FolderEntry> rightEntries = files(right);
    AlignmentInput input;
    input.entries = {&leftEntries, &rightEntries, nullptr};
    input.settings = settings;
    input.overrides = overrides;
    QStringList result;
    for (const AlignedLine &line : alignNames(input)) {
        const QString first = line[0] < 0 ? QString() : left.at(line[0]);
        const QString second = line[1] < 0 ? QString() : right.at(line[1]);
        result.append(first + QLatin1Char('|') + second);
    }
    return result;
}

} // namespace

void TestFolderRules::file_masks_match_as_documented()
{
    QVERIFY(WildcardPattern(QStringLiteral("*.*")).matches(QStringLiteral("README")));
    QVERIFY(WildcardPattern(QStringLiteral("*.")).matches(QStringLiteral("README")));
    QVERIFY(!WildcardPattern(QStringLiteral("*.")).matches(QStringLiteral("a.txt")));
    QVERIFY(WildcardPattern(QStringLiteral("[!ac-g]*.txt")).matches(QStringLiteral("b1.txt")));
    QVERIFY(!WildcardPattern(QStringLiteral("[!ac-g]*.txt")).matches(QStringLiteral("d1.txt")));
    QVERIFY(WildcardPattern(QStringLiteral("a[[]1]")).matches(QStringLiteral("a[1]")));
    QVERIFY(FileMask(QStringLiteral("Windows\\*.txt")).matches({QStringLiteral("Windows"), QStringLiteral("a.txt")}));
    QVERIFY(!FileMask(QStringLiteral(".\\Windows\\*.txt"))
                 .matches({QStringLiteral("x"), QStringLiteral("Windows"), QStringLiteral("a.txt")}));
}

void TestFolderRules::the_filters_edit_includes_and_excludes()
{
    const auto lists = NameFilterLists::fromText(QStringLiteral("*.cpp;*.h;-moc_*;-build/"));
    QCOMPARE(lists.toText(), QStringLiteral("*.cpp;*.h;-moc_*;-build/"));
    const NameFilter filter(lists);
    QCOMPARE(filter.fileState(QStringLiteral("a.cpp"), FilterState::Included), FilterState::Included);
    QCOMPARE(filter.fileState(QStringLiteral("moc_a.cpp"), FilterState::Included), FilterState::Excluded);
    QCOMPARE(filter.fileState(QStringLiteral("a.txt"), FilterState::Included), FilterState::Excluded);
    QCOMPARE(filter.folderState(QStringLiteral("src/build"), FilterState::Included), FilterState::Excluded);
    QCOMPARE(NameFilterLists::fromText(QStringLiteral("*.*")).toText(), QStringLiteral("*.*"));
}

void TestFolderRules::an_included_folder_brings_its_subfolders()
{
    const NameFilter simple(NameFilterLists::fromText(QStringLiteral("Source/")));
    QCOMPARE(simple.folderState(QStringLiteral("Source"), FilterState::Included), FilterState::Included);
    QCOMPARE(simple.folderState(QStringLiteral("Source/deep"), FilterState::Included), FilterState::Included);
    QCOMPARE(simple.folderState(QStringLiteral("Other"), FilterState::Included), FilterState::Excluded);
    const NameFilter anywhere(NameFilterLists::fromText(QStringLiteral(".../Source/")));
    QCOMPARE(anywhere.folderState(QStringLiteral("Other"), FilterState::Included), FilterState::Passed);
    QCOMPARE(anywhere.folderState(QStringLiteral("Other/Source"), FilterState::Passed), FilterState::Included);
    QCOMPARE(anywhere.fileState(QStringLiteral("Other/a.txt"), FilterState::Passed), FilterState::Excluded);
}

void TestFolderRules::timestamps_follow_tolerance_and_hour_settings()
{
    ComparisonSettings settings;
    FolderEntry left;
    FolderEntry right;
    right.modified = 2000;
    QVERIFY(quickTests(left, right, settings).same);
    right.modified = 2001;
    QCOMPARE(quickTests(left, right, settings).newer, 1);
    right.modified = 3600 * 1000 + 1500;
    QVERIFY(!quickTests(left, right, settings).same);
    settings.ignoreDaylightSaving = true;
    QVERIFY(quickTests(left, right, settings).same);
    right.modified = 6 * 3600 * 1000;
    QVERIFY(!quickTests(left, right, settings).same);
    settings.ignoreTimezone = true;
    QVERIFY(quickTests(left, right, settings).same);
}

void TestFolderRules::names_line_up()
{
    ComparisonSettings settings;
    QCOMPARE(aligned({QStringLiteral("makefile"), QStringLiteral("Makefile")}, {QStringLiteral("Makefile")}, settings,
                     {}),
             (QStringList{QStringLiteral("Makefile|Makefile"), QStringLiteral("makefile|")}));
    QCOMPARE(aligned({QStringLiteral("Photo.JPG")}, {QStringLiteral("photo.jpg")}, settings, {}),
             QStringList{QStringLiteral("Photo.JPG|photo.jpg")});
    const QString composed = QStringLiteral(u"café.txt");
    const QString decomposed = QStringLiteral(u"café.txt");
    QCOMPARE(aligned({composed}, {decomposed}, settings, {}).size(), 1);
    settings.alignDifferentExtensions = true;
    QCOMPARE(aligned({QStringLiteral("a.jpg")}, {QStringLiteral("a.png")}, settings, {}),
             QStringList{QStringLiteral("a.jpg|a.png")});
}

void TestFolderRules::alignment_overrides_line_up_different_names()
{
    const AlignmentOverride masks{QStringLiteral("x*.jpg"), QStringLiteral("y*.jpg"), false, {}};
    QCOMPARE(aligned({QStringLiteral("x1.jpg"), QStringLiteral("x2.jpg")},
                     {QStringLiteral("y2.jpg"), QStringLiteral("y1.jpg")}, {}, {masks}),
             (QStringList{QStringLiteral("x1.jpg|y1.jpg"), QStringLiteral("x2.jpg|y2.jpg")}));
    const AlignmentOverride expression{QStringLiteral("^(.*)-old\\.c$"), QStringLiteral("$1.c"), true, {}};
    QCOMPARE(aligned({QStringLiteral("main-old.c")}, {QStringLiteral("main.c")}, {}, {expression}),
             QStringList{QStringLiteral("main-old.c|main.c")});
    const auto manual = AlignmentOverride::between(QStringLiteral("notes [1].txt"), QStringLiteral("todo.md"), {});
    QCOMPARE(aligned({QStringLiteral("notes [1].txt")}, {QStringLiteral("todo.md")}, {}, {manual}),
             QStringList{QStringLiteral("notes [1].txt|todo.md")});
}

void TestFolderRules::settings_survive_a_saved_session()
{
    FolderSettings settings;
    settings.sides[0].folder = QStringLiteral("/home/me/left");
    settings.comparison.contentMethod = ContentMethod::Crc;
    settings.comparison.timestampToleranceSeconds = 5;
    settings.handling.followLinks = true;
    settings.nameFilter.excludeFolders = {QStringLiteral("build")};
    OtherFilter filter;
    filter.kind = OtherFilter::Kind::LargerThan;
    filter.bytes = qint64(5) << 30;
    settings.otherFilters = {filter};
    settings.alignmentOverrides = {{QStringLiteral("*.gif"), QStringLiteral("*.png"), false, {}}};
    settings.view.statuses = {ItemStatus::LeftNewer, ItemStatus::LeftOrphan};
    settings.view.structure = FolderStructure::OnlyFiles;
    const QByteArray saved = QJsonDocument(settings.toJson()).toJson();
    QVERIFY(FolderSettings::fromJson(QJsonDocument::fromJson(saved).object()) == settings);

    // A session from which something is missing.
    QVERIFY(FolderSettings::fromJson({}) == FolderSettings());
}

QTEST_GUILESS_MAIN(TestFolderRules)
#include "test_folder_rules.moc"
