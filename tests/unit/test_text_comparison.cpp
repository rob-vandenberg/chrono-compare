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

#include "compare/difference_sections.h"
#include "compare/text_comparison.h"

#include <QtTest>

// --- Version ------------------------------------------------------------
// test_text_comparison.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

using namespace chrono_compare;

namespace {

ComparedText text(const QStringList &lines)
{
    ComparedText result;
    result.lines = lines;
    return result;
}

TextComparison compared(const QStringList &left, const QStringList &right, const TextCompareSettings &settings = {})
{
    return *TextComparison::compare(text(left), text(right), settings);
}

// The rows as "left:right" pairs, "-" for nothing, with ~ and ! for
// unimportant and important differences.
QString shown(const TextComparison &comparison)
{
    QStringList rows;
    for (const ComparisonRow &row : comparison.rows()) {
        QString entry = (row.left < 0 ? QStringLiteral("-") : QString::number(row.left)) + u':'
                        + (row.right < 0 ? QStringLiteral("-") : QString::number(row.right));
        if (row.kind != DifferenceKind::Same)
            entry += row.kind == DifferenceKind::Important ? u'!' : u'~';
        rows.append(entry);
    }
    return rows.join(u' ');
}

// A program file as people have them, with many repeated short lines.
QStringList sourceFile(int functions)
{
    QStringList lines;
    for (int i = 0; i < functions; ++i) {
        lines << QStringLiteral("int function%1(int value)").arg(i) << QStringLiteral("{")
              << QStringLiteral("    if (value > %1)").arg(i % 7) << QStringLiteral("        return value;")
              << QStringLiteral("    value += step%1();").arg(i) << QStringLiteral("    log(value);")
              << QStringLiteral("    return value * 2;") << QStringLiteral("}") << QString();
    }
    return lines;
}

} // namespace

class TestTextComparison : public QObject
{
    Q_OBJECT

private slots:
    void every_method_finds_an_inserted_and_a_changed_line_data();
    void every_method_finds_an_inserted_and_a_changed_line();
    void unaligned_compares_line_by_line();
    void never_align_differences_shows_changes_as_deleted_and_added();
    void closeness_puts_the_changed_line_beside_its_old_form();
    void a_small_skew_tolerance_does_not_look_past_a_large_insertion();
    void align_with_and_isolate_hold();
    void whitespace_and_case_follow_the_settings();
    void line_endings_count_only_when_asked();
    void a_changed_comment_is_unimportant();
    void blank_orphan_lines_follow_the_setting();
    void replacements_make_a_rename_unimportant_in_their_direction();
    void a_regular_expression_replacement_uses_its_groups();
    void the_changed_characters_are_found();
    void sections_and_navigation();
    void ignored_lines_are_no_difference();
    void an_edit_gives_the_same_result_as_comparing_again();
    void an_empty_file_is_all_orphans();
    void a_cancelled_comparison_gives_nothing();
    void twenty_thousand_lines_are_compared_quickly_data();
    void twenty_thousand_lines_are_compared_quickly();
};

void TestTextComparison::every_method_finds_an_inserted_and_a_changed_line_data()
{
    QTest::addColumn<int>("method");
    QTest::newRow("standard") << int(AlignmentMethod::Standard);
    QTest::newRow("myers") << int(AlignmentMethod::Myers);
    QTest::newRow("patience") << int(AlignmentMethod::Patience);
}

void TestTextComparison::every_method_finds_an_inserted_and_a_changed_line()
{
    QFETCH(int, method);
    TextCompareSettings settings;
    settings.alignment.method = AlignmentMethod(method);
    const QStringList left{"one", "two", "three", "four", "five"};
    const QStringList right{"one", "new", "two", "three", "4our", "five"};
    QCOMPARE(shown(compared(left, right, settings)), "0:0 -:1! 1:2 2:3 3:4! 4:5");
}

void TestTextComparison::unaligned_compares_line_by_line()
{
    TextCompareSettings settings;
    settings.alignment.method = AlignmentMethod::Unaligned;
    QCOMPARE(shown(compared({"a", "b"}, {"x", "a", "b"}, settings)), "0:0! 1:1! -:2!");
}

void TestTextComparison::never_align_differences_shows_changes_as_deleted_and_added()
{
    TextCompareSettings settings;
    settings.alignment.neverAlignDifferences = true;
    QCOMPARE(shown(compared({"a", "old text", "  c"}, {"a", "new text", "c"}, settings)), "0:0 1:-! -:1! 2:2~");
}

void TestTextComparison::closeness_puts_the_changed_line_beside_its_old_form()
{
    const QStringList left{"begin", "the quick brown fox", "end"};
    const QStringList right{"begin", "something else", "the quick red fox", "end"};
    QCOMPARE(shown(compared(left, right)), "0:0 -:1! 1:2! 2:3");
    TextCompareSettings settings;
    settings.alignment.closenessMatching = false;
    QCOMPARE(shown(compared(left, right, settings)), "0:0 1:1! -:2! 2:3");
}

void TestTextComparison::a_small_skew_tolerance_does_not_look_past_a_large_insertion()
{
    QStringList right;
    for (int i = 0; i < 30; ++i)
        right << QStringLiteral("inserted %1").arg(i);
    right << "shared" << "x";
    for (int i = 0; i < 30; ++i)
        right << QStringLiteral("also inserted %1").arg(i);
    const QStringList left{"a", "shared", "b"};
    TextCompareSettings settings;
    QVERIFY(shown(compared(left, right, settings)).contains(" 1:30 "));
    settings.alignment.skewTolerance = 10;
    QVERIFY(!shown(compared(left, right, settings)).contains(" 1:30 "));
}

void TestTextComparison::align_with_and_isolate_hold()
{
    TextCompareSettings settings;
    settings.constraints.alignments = {{0, 1}};
    QCOMPARE(shown(compared({"a", "b"}, {"a", "b"}, settings)), "-:0! 0:1! 1:-!");
    settings.constraints.alignments.clear();
    settings.constraints.isolated = {{CompareSide::Left, 1, 1}};
    QCOMPARE(shown(compared({"a", "b", "c"}, {"a", "b", "c"}, settings)), "0:0 1:-! -:1! 2:2");
}

void TestTextComparison::whitespace_and_case_follow_the_settings()
{
    const QStringList left{"  indented", "end ", "in side", "Case"};
    const QStringList right{"indented", "end", "in  side", "case"};
    QCOMPARE(shown(compared(left, right)), "0:0~ 1:1~ 2:2! 3:3!");
    TextCompareSettings settings;
    settings.importance.leadingWhitespace = true;
    settings.importance.trailingWhitespace = true;
    settings.importance.embeddedWhitespace = false;
    settings.importance.characterCase = false;
    QCOMPARE(shown(compared(left, right, settings)), "0:0! 1:1! 2:2~ 3:3~");
}

void TestTextComparison::line_endings_count_only_when_asked()
{
    ComparedText left = text({"a", "b"});
    ComparedText right = left;
    left.endings = {ComparedLineEnding::CrLf, ComparedLineEnding::Lf};
    TextCompareSettings settings;
    QCOMPARE(shown(*TextComparison::compare(left, right, settings)), "0:0 1:1");
    settings.importance.compareLineEndings = true;
    const TextComparison comparison = *TextComparison::compare(left, right, settings);
    QCOMPARE(shown(comparison), "0:0! 1:1");
    QCOMPARE(comparison.differences(0).size(), 1);
}

void TestTextComparison::a_changed_comment_is_unimportant()
{
    constexpr int comment = 7;
    const auto withComments = [](const QStringList &lines) {
        ComparedText result = text(lines);
        result.elements = [lines](int line) {
            const int start = int(lines.at(line).indexOf("//"));
            return start < 0 ? QList<ElementRange>()
                             : QList<ElementRange>{{start, int(lines.at(line).size()) - start, comment}};
        };
        return result;
    };
    TextCompareSettings settings;
    settings.importance.elements[comment] = {false, true};
    const TextComparison comparison = *TextComparison::compare(withComments({"run(); // old", "a = 1; // x"}),
                                                               withComments({"run(); // new", "a = 2; // y"}), settings);
    QCOMPARE(shown(comparison), "0:0~ 1:1!");
    const QList<LineDifference> differences = comparison.differences(1);
    QCOMPARE(differences.size(), 2);
    QCOMPARE(differences.at(0), (LineDifference{4, 1, 4, 1, DifferenceKind::Important, false}));
    QCOMPARE(differences.at(1), (LineDifference{10, 1, 10, 1, DifferenceKind::Unimportant, false}));
}

void TestTextComparison::blank_orphan_lines_follow_the_setting()
{
    TextCompareSettings settings;
    QCOMPARE(shown(compared({"a", "b"}, {"a", "", "b"}, settings)), "0:0 -:1~ 1:2");
    settings.importance.orphanLinesAlwaysImportant = true;
    QCOMPARE(shown(compared({"a", "b"}, {"a", "", "b"}, settings)), "0:0 -:1! 1:2");
}

void TestTextComparison::replacements_make_a_rename_unimportant_in_their_direction()
{
    TextCompareSettings settings;
    settings.replacements = {{"oldName", "newName", true, true, false, ReplacementSide::Left}};
    const QStringList before{"call(oldName, oldName);", "oldNames"};
    const QStringList after{"call(newName, oldName);", "newNames"};
    const TextComparison comparison = compared(before, after, settings);
    // "oldNames" is another word.
    QCOMPARE(shown(comparison), "0:0~ 1:1!");
    QVERIFY(comparison.rows()[0].replacement);
    QCOMPARE(comparison.differences(0),
             (QList<LineDifference>{{5, 7, 5, 7, DifferenceKind::Unimportant, true}}));
    QCOMPARE(nextReplacement(comparison, {0, -1}), (DifferencePosition{0, 0}));
    QCOMPARE(shown(compared(after, before, settings)), "0:0! 1:1!");
    settings.replacements[0].side = ReplacementSide::Either;
    QCOMPARE(shown(compared(after, before, settings)), "0:0~ 1:1!");
}

void TestTextComparison::a_regular_expression_replacement_uses_its_groups()
{
    TextCompareSettings settings;
    settings.replacements = {{"get(\\w+)\\(\\)", "$1", true, false, true, ReplacementSide::Left},
                             {"(unfinished", "x", true, false, true, ReplacementSide::Left}};
    QCOMPARE(shown(compared({"x = getWidth() + 1"}, {"x = Width + 1"}, settings)), "0:0~");
}

void TestTextComparison::the_changed_characters_are_found()
{
    const TextComparison comparison = compared({"value = compute(first, 10);"}, {"value = compute(second, 10);"});
    const QList<LineDifference> differences = comparison.differences(0);
    QCOMPARE(differences.size(), 1);
    QCOMPARE(differences.first(), (LineDifference{16, 5, 16, 6, DifferenceKind::Important, false}));
}

void TestTextComparison::sections_and_navigation()
{
    const TextComparison comparison = compared({"a", "b", "c", "d", " e", "f"}, {"A1", "b", "c", "X Y", "e", "f", "g"});
    QCOMPARE(shown(comparison), "0:0! 1:1 2:2 3:3! 4:4~ 5:5 -:6!");
    const QList<DifferenceSection> sections = differenceSections(comparison);
    QCOMPARE(sections.size(), 3);
    QCOMPARE(sections.at(1).rowCount, 2);
    QCOMPARE(differenceSections(comparison, {true, false}).at(1).rowCount, 1);
    QCOMPARE(differenceSections(comparison, {false, true}).size(), 4);
    QCOMPARE(sectionAt(sections, 4), 1);
    QCOMPARE(nextSection(sections, 0), 1);
    QCOMPARE(nextSection(sections, 6), -1);
    QCOMPARE(nextSection(sections, 6, true), 0);
    QCOMPARE(previousSection(sections, 4), 0);
    QCOMPARE(previousSection(sections, 0), -1);
    QCOMPARE(nextDifference(comparison, {0, 0}), (DifferencePosition{3, 0}));
    QCOMPARE(nextDifference(comparison, {3, 0}, true), (DifferencePosition{6, 0}));
    QCOMPARE(previousDifference(comparison, {3, 0}), (DifferencePosition{0, 0}));
    const ComparisonStatistics statistics = comparisonStatistics(comparison);
    QCOMPARE(statistics.sameLines, 3);
    QCOMPARE(statistics.importantLines, 2);
    QCOMPARE(statistics.unimportantLines, 1);
    QCOMPARE(statistics.importantRightOrphans, 1);
    const QList<ThumbnailLine> lines = thumbnail(comparison, 100);
    QCOMPARE(lines.size(), 7);
    QVERIFY(lines.last().kind == DifferenceKind::Important && !lines.last().left && lines.last().right);
    QCOMPARE(thumbnail(comparison, 2).size(), 2);
}

void TestTextComparison::ignored_lines_are_no_difference()
{
    ComparedText left = text({"a", "b"});
    left.ignoredLines = {0};
    const TextComparison comparison = *TextComparison::compare(left, text({"x", "y"}), {});
    QCOMPARE(differenceSections(comparison).size(), 1);
    QCOMPARE(comparisonStatistics(comparison).ignoredLines, 1);
}

void TestTextComparison::an_edit_gives_the_same_result_as_comparing_again()
{
    const QStringList left = sourceFile(60);
    QStringList right = left;
    right[200] = "    log(changed);";
    right.remove(350, 9);
    const TextComparison before = compared(left, right);
    // Copies a line over, removes three lines, then types two new ones.
    QStringList now = right;
    now[200] = left[200];
    std::optional<TextComparison> after = before.afterEdit(text(now), {CompareSide::Right, 200, 1, 1});
    QCOMPARE(shown(*after), shown(compared(left, now)));
    now.remove(100, 3);
    after = after->afterEdit(text(now), {CompareSide::Right, 100, 3, 0});
    QCOMPARE(shown(*after), shown(compared(left, now)));
    now << "typed at the end" << "and one more";
    after = after->afterEdit(text(now), {CompareSide::Right, int(now.size()) - 2, 0, 2});
    QCOMPARE(shown(*after), shown(compared(left, now)));
}

void TestTextComparison::an_empty_file_is_all_orphans()
{
    QCOMPARE(shown(compared({}, {"a", "b"})), "-:0! -:1!");
    const TextComparison empty = compared({}, {});
    QCOMPARE(shown(empty), "");
    QVERIFY(!nextDifference(empty, {0, -1}));
    QCOMPARE(shown(*empty.afterEdit(text({"x"}), {CompareSide::Left, 0, 0, 1})), "0:-!");
}

void TestTextComparison::a_cancelled_comparison_gives_nothing()
{
    CompareControl control;
    control.isCancelled = [] { return true; };
    QVERIFY(!TextComparison::compare(text({"a"}), text({"b"}), {}, control));
}

void TestTextComparison::twenty_thousand_lines_are_compared_quickly_data()
{
    every_method_finds_an_inserted_and_a_changed_line_data();
}

void TestTextComparison::twenty_thousand_lines_are_compared_quickly()
{
    QFETCH(int, method);
    const QStringList left = sourceFile(2200);
    QStringList right;
    for (int i = 0; i < left.size(); ++i) {
        if (i % 50 == 7)
            right << QStringLiteral("// added %1").arg(i);
        right << (i % 70 == 5 ? left.at(i) + QStringLiteral(" // changed") : left.at(i));
    }
    TextCompareSettings settings;
    settings.alignment.method = AlignmentMethod(method);
    int lastPercent = 0;
    bool ascends = true;
    CompareControl control;
    control.progress = [&](int percent) {
        ascends = ascends && percent >= lastPercent;
        lastPercent = percent;
    };
    const TextComparison comparison = *TextComparison::compare(text(left), text(right), settings, control);
    QCOMPARE(comparisonStatistics(comparison).sameLines, int(left.size()) - 283);
    QCOMPARE(lastPercent, 100);
    QVERIFY(ascends);
}

QTEST_GUILESS_MAIN(TestTextComparison)
#include "test_text_comparison.moc"
