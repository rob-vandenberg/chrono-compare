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

#include "compare/text_merge.h"

#include <QtTest>

// --- Version ------------------------------------------------------------
// test_text_merge.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Without a center lines of one side are taken
// v0.0.4: Initial release

using namespace chrono_compare;

namespace {

ComparedText text(const QStringList &lines)
{
    ComparedText result;
    result.lines = lines;
    return result;
}

TextMerge merged(const QStringList &left, const QStringList &center, const QStringList &right,
                 const MergeSettings &settings = {})
{
    return *TextMerge::merge({text(left), text(center), text(right)}, settings);
}

QStringList output(const TextMerge &merge)
{
    QStringList result;
    for (const MergeOutputLine &line : merge.output())
        result.append(line.text);
    return result;
}

MergeSection firstConflict(const TextMerge &merge)
{
    return merge.sectionOf(merge.nextConflictSection(-1));
}

const QStringList base{"1", "2", "3", "4", "5", "6", "7", "8", "9"};

QStringList changed(int line, const QString &value)
{
    QStringList result = base;
    result[line] = value;
    return result;
}

} // namespace

class TestTextMerge : public QObject
{
    Q_OBJECT

private slots:
    void changes_far_apart_are_both_taken();
    void insertions_and_deletions_are_taken();
    void the_same_change_is_no_conflict();
    void a_conflict_stays_as_the_center_until_a_side_is_taken();
    void nearby_changes_are_a_conflict_unless_told_otherwise();
    void both_sides_inserting_different_lines_is_one_conflict();
    void taking_a_line_leaves_the_rest();
    void typed_text_replaces_a_section_and_can_be_taken_back();
    void without_a_center_a_changed_line_is_a_conflict();
    void a_last_line_without_an_ending_gets_one_when_lines_follow();
    void unimportant_differences_can_be_ignored();
    void a_cancelled_merge_gives_nothing();
};

void TestTextMerge::changes_far_apart_are_both_taken()
{
    const TextMerge merge = merged(changed(0, "left"), base, changed(8, "right"));
    QVERIFY(!merge.hasConflicts());
    QCOMPARE(output(merge), (QStringList{"left", "2", "3", "4", "5", "6", "7", "8", "right"}));
    QCOMPARE(merge.statistics().leftChangeLines, 1);
    QCOMPARE(merge.statistics().rightChangeLines, 1);
    QCOMPARE(merge.nextDifferenceSection(0), 8);
    QCOMPARE(merge.previousDifferenceSection(8), 0);
    QCOMPARE(merge.nextTaken(MergeSource::Right, 0), 8);
}

void TestTextMerge::insertions_and_deletions_are_taken()
{
    QStringList left = base;
    left.insert(1, "inserted left");
    QStringList right = base;
    right.remove(6);
    const TextMerge merge = merged(left, base, right);
    QVERIFY(!merge.hasConflicts());
    QCOMPARE(output(merge), (QStringList{"1", "inserted left", "2", "3", "4", "5", "6", "8", "9"}));
}

void TestTextMerge::the_same_change_is_no_conflict()
{
    QStringList both = changed(4, "both");
    both.insert(0, "new first line");
    both.removeLast();
    const TextMerge merge = merged(both, base, both);
    QVERIFY(!merge.hasConflicts());
    QCOMPARE(output(merge), both);
    QCOMPARE(merge.statistics().sameChangeLines, 3);
}

void TestTextMerge::a_conflict_stays_as_the_center_until_a_side_is_taken()
{
    TextMerge merge = merged(changed(4, "left"), base, changed(4, "right"));
    QVERIFY(merge.hasConflicts());
    QCOMPARE(output(merge), base);
    const MergeSection section = firstConflict(merge);
    QCOMPARE(section.firstRow, 4);
    QCOMPARE(section.rowCount, 1);
    merge.take(section.firstRow, section.rowCount, MergeTake::RightThenLeft);
    QVERIFY(!merge.hasConflicts());
    QCOMPARE(merge.state(4), MergeState::DifferentChange);
    QCOMPARE(output(merge).mid(3, 4), (QStringList{"4", "right", "left", "6"}));
    merge.take(section.firstRow, section.rowCount, MergeTake::Right);
    QCOMPARE(output(merge), changed(4, "right"));
}

void TestTextMerge::nearby_changes_are_a_conflict_unless_told_otherwise()
{
    QCOMPARE(firstConflict(merged(changed(2, "left"), base, changed(5, "right"))).rowCount, 4);
    QVERIFY(!merged(changed(2, "left"), base, changed(6, "right")).hasConflicts());
    MergeSettings settings;
    settings.onlyDifferentChangeLines = true;
    const TextMerge merge = merged(changed(2, "left"), base, changed(3, "right"), settings);
    QVERIFY(!merge.hasConflicts());
    QCOMPARE(output(merge).mid(1, 4), (QStringList{"2", "left", "right", "5"}));
}

void TestTextMerge::both_sides_inserting_different_lines_is_one_conflict()
{
    QStringList left = base;
    left.insert(4, "left line");
    left.insert(5, "another by the left");
    QStringList right = base;
    right.insert(4, "by the right");
    MergeSettings settings;
    settings.onlyDifferentChangeLines = true;
    TextMerge merge = merged(left, base, right, settings);
    QCOMPARE(firstConflict(merge).rowCount, 2);
    QCOMPARE(output(merge), base);
    const MergeSection section = firstConflict(merge);
    merge.take(section.firstRow, section.rowCount, MergeTake::LeftThenRight);
    QCOMPARE(output(merge).mid(3, 5),
             (QStringList{"4", "left line", "another by the left", "by the right", "5"}));
}

void TestTextMerge::taking_a_line_leaves_the_rest()
{
    QStringList left = changed(3, "left 4");
    left[4] = "left 5";
    QStringList right = changed(3, "right 4");
    right[4] = "right 5";
    TextMerge merge = merged(left, base, right);
    merge.take(3, 1, MergeTake::Left);
    QCOMPARE(output(merge).mid(3, 2), (QStringList{"left 4", "5"}));
    QCOMPARE(firstConflict(merge).firstRow, 4);
    QCOMPARE(merge.nextConflictSection(0), 4);
}

void TestTextMerge::typed_text_replaces_a_section_and_can_be_taken_back()
{
    TextMerge merge = merged(changed(4, "left"), base, changed(4, "right"));
    merge.edit(4, 1, {"typed", "twice"});
    QCOMPARE(output(merge).mid(3, 4), (QStringList{"4", "typed", "twice", "6"}));
    QCOMPARE(merge.nextEdit(0), 4);
    QVERIFY(merge.hasConflicts());
    merge.setConflict(4, 1, false);
    QVERIFY(!merge.hasConflicts());
    merge.take(4, 1, MergeTake::Left);
    QCOMPARE(output(merge), changed(4, "left"));
}

void TestTextMerge::without_a_center_a_changed_line_is_a_conflict()
{
    TextMerge merge = *TextMerge::merge({text({"a", "b", "c"}), std::nullopt, text({"a", "x", "c", "d"})}, {});
    // A line of one side only is taken.
    QCOMPARE(merge.statistics().conflictSections, 1);
    QCOMPARE(output(merge), (QStringList{"a", "b", "c", "d"}));
    merge.take(0, int(merge.rows().size()), MergeTake::Right);
    QCOMPARE(output(merge), (QStringList{"a", "x", "c", "d"}));
    QVERIFY(!merge.hasConflicts());
}

void TestTextMerge::a_last_line_without_an_ending_gets_one_when_lines_follow()
{
    ComparedText center = text({"a", "b"});
    center.endings = {ComparedLineEnding::CrLf, ComparedLineEnding::None};
    ComparedText left = text({"a", "b", "c"});
    left.endings = {ComparedLineEnding::CrLf, ComparedLineEnding::CrLf, ComparedLineEnding::None};
    const TextMerge merge = *TextMerge::merge({left, center, center}, {});
    QCOMPARE(merge.output().at(1).ending, ComparedLineEnding::CrLf);
    QCOMPARE(merge.output().at(2).ending, ComparedLineEnding::None);
}

void TestTextMerge::unimportant_differences_can_be_ignored()
{
    QCOMPARE(output(merged(changed(0, "  1"), base, base)).first(), "  1");
    MergeSettings settings;
    settings.ignoreUnimportant = true;
    QCOMPARE(output(merged(changed(0, "  1"), base, base, settings)), base);
}

void TestTextMerge::a_cancelled_merge_gives_nothing()
{
    CompareControl control;
    control.isCancelled = [] { return true; };
    QVERIFY(!TextMerge::merge({text({"a"}), text({"a"}), text({"b"})}, {}, control));
}

QTEST_GUILESS_MAIN(TestTextMerge)
#include "test_text_merge.moc"
