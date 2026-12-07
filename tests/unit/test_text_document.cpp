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

#include "textdocument/aligned_rows.h"
#include "textdocument/comparison_rows.h"
#include "textdocument/document_operations.h"
#include "textdocument/line_bookmarks.h"
#include "textdocument/text_document.h"
#include "textdocument/text_search.h"

#include <QtTest>

// --- Version ------------------------------------------------------------
// test_text_document.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

using namespace chrono_compare;

namespace {

TextLines lines(const QStringList& texts, LineEnding ending = LineEnding::LineFeed)
{
    TextLines made;
    for (const QString& text : texts) {
        made.push_back({text, ending});
    }
    return made;
}

QStringList texts(const TextDocument& document)
{
    QStringList made;
    for (const TextLine& line : document.fileLines()) {
        made.append(line.text);
    }
    return made;
}

TextPosition type(TextDocument& document, TextPosition place, const QString& text)
{
    for (const QChar character : text) {
        place = document.replace({place, place}, QString(character), EditKind::Typing);
    }
    return place;
}

// The lines of a side as its pane shows them; "-" for a gap.
QStringList shown(const AlignedRows& rows, int side)
{
    QStringList made;
    for (const AlignedRow& row : rows.rows()) {
        const int line = row.lines[size_t(side)];
        made.append(row.hidden > 0 ? QStringLiteral("+%1").arg(row.hidden)
                                   : line < 0 ? QStringLiteral("-") : rows.document(side).line(line));
    }
    return made;
}

} // namespace

class TestTextDocument : public QObject
{
    Q_OBJECT

private slots:
    void typed_words_are_undone_one_by_one();
    void undo_back_to_the_saved_state_is_not_modified();
    void a_file_keeps_its_endings_and_its_missing_last_one();
    void indentation_and_conversions_are_single_steps();
    void search_finds_wraps_and_replaces();
    void bookmarks_follow_the_edits();
    void aligned_rows_follow_an_edit_until_the_next_comparison();
    void an_edited_comparison_equals_a_new_one();
    void filtered_rows_show_the_differences_with_context();
};

void TestTextDocument::typed_words_are_undone_one_by_one()
{
    TextDocument document;
    document.setLines(lines({QStringLiteral("start ")}));
    type(document, {0, 6}, QStringLiteral("two words"));
    QCOMPARE(document.line(0), QStringLiteral("start two words"));
    document.undo();
    QCOMPARE(document.line(0), QStringLiteral("start two "));
    document.undo();
    QCOMPARE(document.line(0), QStringLiteral("start "));
    QVERIFY(!document.canUndo());
    document.redo();
    document.redo();
    QCOMPARE(document.line(0), QStringLiteral("start two words"));
}

void TestTextDocument::undo_back_to_the_saved_state_is_not_modified()
{
    TextDocument document;
    document.setLines(lines({QStringLiteral("a"), QStringLiteral("b")}));
    document.replace({{0, 1}, {1, 0}}, QString());
    QCOMPARE(texts(document), QStringList{QStringLiteral("ab")});
    QVERIFY(document.isModified());
    QCOMPARE(document.nextEditedLine(-1), 0);
    document.undo();
    QVERIFY(!document.isModified());
    QCOMPARE(document.nextEditedLine(-1), -1);
    document.redo();
    document.setSaved();
    QVERIFY(!document.isModified());
    document.undo();
    QVERIFY(document.isModified());
    // Another edit: the saved state cannot come back.
    document.replace({{0, 0}, {0, 0}}, QStringLiteral("x"));
    document.undo();
    QVERIFY(document.isModified());
    document.forgetUndoSteps();
    QVERIFY(document.isModified() && !document.canUndo());
}

void TestTextDocument::a_file_keeps_its_endings_and_its_missing_last_one()
{
    TextDocument document;
    TextLines read = lines({QStringLiteral("one"), QStringLiteral("two")}, LineEnding::CarriageReturnLineFeed);
    read.push_back({QStringLiteral("last"), LineEnding::None});
    document.setLines(read);
    QVERIFY(document.fileLines() == read);
    // Pasted text gets the endings of the file.
    document.replace({{1, 0}, {1, 0}}, QStringLiteral("pasted\nlines\n"));
    const TextLines now = document.fileLines();
    QCOMPARE(int(now.size()), 5);
    QVERIFY(now[1].ending == LineEnding::CarriageReturnLineFeed && now[4].ending == LineEnding::None);
    document.undo();
    QVERIFY(document.fileLines() == read);
    // An emptied document has no lines.
    document.replace({{0, 0}, document.end()}, QString());
    QCOMPARE(document.fileLineCount(), 0);
    QCOMPARE(document.lineCount(), 1);
}

void TestTextDocument::indentation_and_conversions_are_single_steps()
{
    TextDocument document;
    document.setLines(lines({QStringLiteral("\tone  "), QStringLiteral("    two"), QString()}));
    increaseIndent(document, 0, 2, {4, true});
    QCOMPARE(texts(document), (QStringList{QStringLiteral("    \tone  "), QStringLiteral("        two"), QString()}));
    decreaseIndent(document, 0, 2, {4, true});
    decreaseIndent(document, 1, 1, {4, true});
    QCOMPARE(document.line(1), QStringLiteral("two"));
    for (int i = 0; i < 3; ++i) {
        document.undo();
    }
    QCOMPARE(document.line(0), QStringLiteral("\tone  "));
    convertTabsToSpaces(document, 4);
    trimTrailingWhitespace(document);
    QCOMPARE(document.line(0), QStringLiteral("    one"));
    convertLeadingSpacesToTabs(document, 4);
    QCOMPARE(document.line(1), QStringLiteral("\ttwo"));
    convertLineEndings(document, LineEnding::CarriageReturnLineFeed);
    QVERIFY(document.ending(0) == LineEnding::CarriageReturnLineFeed);
    for (int i = 0; i < 4; ++i) {
        document.undo();
    }
    QVERIFY(!document.isModified());
}

void TestTextDocument::search_finds_wraps_and_replaces()
{
    TextDocument document;
    document.setLines(lines({QStringLiteral("apples and Apple"), QStringLiteral("an apple"), QStringLiteral("x12y")}));
    SearchOptions options{QStringLiteral("apple"), false, false, true, true};
    TextSearch words(options);
    auto match = words.next(document, {0, 0});
    QVERIFY(match && match->range.start == (TextPosition{0, 11}));
    match = words.next(document, match->range.end);
    QVERIFY(match && match->range.start == (TextPosition{1, 3}));
    match = words.next(document, match->range.end);
    QVERIFY(match && match->wrapped && match->range.start == (TextPosition{0, 11}));
    match = words.previous(document, {0, 11});
    QVERIFY(match && match->wrapped && match->range.start == (TextPosition{1, 3}));
    options.wrap = false;
    QVERIFY(!TextSearch(options).next(document, {1, 8}));

    QCOMPARE(TextSearch({QStringLiteral("(\\d)(\\d)"), true}).replaceAll(document, QStringLiteral("\\2-$1")), 1);
    QCOMPARE(document.line(2), QStringLiteral("x2-1y"));
    QCOMPARE(TextSearch({QStringLiteral("a"), false, true}).replaceAll(document, QString()), 4);
    QCOMPARE(document.line(0), QStringLiteral("pples nd Apple"));
    document.undo();
    QCOMPARE(document.line(0), QStringLiteral("apples and Apple"));
    TextSearch wrong({QStringLiteral("(open"), true});
    QVERIFY(!wrong.isValid() && !wrong.errorText().isEmpty() && !wrong.next(document, {}));
}

void TestTextDocument::bookmarks_follow_the_edits()
{
    TextDocument document;
    document.setLines(lines({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
    LineBookmarks bookmarks(document);
    bookmarks.toggle(3, 1);
    document.replace({{0, 0}, {0, 0}}, QStringLiteral("new\nlines\n"));
    QCOMPARE(bookmarks.line(3), 3);
    document.replace({{3, 0}, {3, 0}}, QStringLiteral("x"));
    QCOMPARE(bookmarks.line(3), 3);
    document.undo();
    document.undo();
    QCOMPARE(bookmarks.bookmarkAt(1), 3);
    bookmarks.toggle(3, 1);
    QCOMPARE(bookmarks.line(3), -1);
}

void TestTextDocument::aligned_rows_follow_an_edit_until_the_next_comparison()
{
    TextDocument left;
    TextDocument right;
    left.setLines(lines({QStringLiteral("a"), QStringLiteral("d")}));
    right.setLines(lines({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}));
    AlignedRows rows;
    rows.addSide(left);
    rows.addSide(right);
    const auto comparison = TextComparison::compare(comparedText(left), comparedText(right), {});
    rows.setRows(comparisonRows(*comparison, {}, left, right), false);
    const QString end;
    QCOMPARE(shown(rows, 0),
             (QStringList{QStringLiteral("a"), QStringLiteral("-"), QStringLiteral("-"), QStringLiteral("d"), end}));
    // A line put in the second gap.
    rows.prepareInsertionAt(2);
    left.replace({{1, 0}, {1, 0}}, QStringLiteral("c\n"));
    QCOMPARE(shown(rows, 0),
             (QStringList{QStringLiteral("a"), QStringLiteral("-"), QStringLiteral("c"), QStringLiteral("d"), end}));
    QCOMPARE(rows.rowOfLine(0, 2), 3);
    // More lines than there are gaps.
    left.replace({{0, 1}, {0, 1}}, QStringLiteral("\nx\ny"));
    QCOMPARE(shown(rows, 0), (QStringList{QStringLiteral("a"), QStringLiteral("x"), QStringLiteral("y"),
                                          QStringLiteral("c"), QStringLiteral("d"), end}));
    QCOMPARE(shown(rows, 1), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("-"),
                                          QStringLiteral("c"), QStringLiteral("d"), end}));
    // Lines deleted on the right leave gaps, or no row at all.
    right.replace({{1, 0}, {3, 0}}, QString());
    QCOMPARE(shown(rows, 1), (QStringList{QStringLiteral("a"), QStringLiteral("-"), QStringLiteral("-"),
                                          QStringLiteral("-"), QStringLiteral("d"), end}));
    left.undo();
    QCOMPARE(int(rows.rows().size()), 4);
    QCOMPARE(shown(rows, 0), (QStringList{QStringLiteral("a"), QStringLiteral("c"), QStringLiteral("d"), end}));
}

void TestTextDocument::an_edited_comparison_equals_a_new_one()
{
    TextDocument left;
    TextDocument right;
    left.setLines(lines({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
    right.setLines(lines({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
    auto comparison = TextComparison::compare(comparedText(left), comparedText(right), {});
    connect(&left, &TextDocument::changed, this, [&](const TextChange& change) {
        const LineEdit edit = comparedEdit(left, CompareSide::Left, change, comparison->left().count());
        comparison = comparison->afterEdit(comparedText(left), edit);
    });
    const auto isCurrent = [&] {
        const auto fresh = TextComparison::compare(comparedText(left), comparedText(right), {});
        if (fresh->rows().size() != comparison->rows().size()) {
            return false;
        }
        for (size_t i = 0; i < fresh->rows().size(); ++i) {
            const ComparisonRow& a = fresh->rows()[i];
            const ComparisonRow& b = comparison->rows()[i];
            if (a.left != b.left || a.right != b.right || a.kind != b.kind) {
                return false;
            }
        }
        return true;
    };
    // At the end of the file, where the empty last line is and is not.
    type(left, left.end(), QStringLiteral("d"));
    QVERIFY(isCurrent());
    left.replace({left.end(), left.end()}, QStringLiteral("\n"));
    QVERIFY(isCurrent());
    left.replace({{2, 0}, left.end()}, QString());
    QVERIFY(isCurrent());
    left.replace({{0, 1}, {1, 0}}, QString());
    QVERIFY(isCurrent());
    while (left.canUndo()) {
        left.undo();
        QVERIFY(isCurrent());
    }
}

void TestTextDocument::filtered_rows_show_the_differences_with_context()
{
    QStringList content;
    for (int i = 0; i < 20; ++i) {
        content.append(QStringLiteral("line %1").arg(i));
    }
    TextDocument left;
    left.setLines(lines(content));
    content[10] = QStringLiteral("changed");
    TextDocument right;
    right.setLines(lines(content));
    const auto comparison = TextComparison::compare(comparedText(left), comparedText(right), {});
    ComparisonRowFilter filter;
    filter.show = ComparisonRowFilter::Show::Differences;
    filter.context = true;
    filter.contextLines = 2;
    AlignedRows rows;
    rows.addSide(left);
    rows.addSide(right);
    rows.setRows(comparisonRows(*comparison, filter, left, right), true);
    QCOMPARE(shown(rows, 1).first(), QStringLiteral("+8"));
    QCOMPARE(shown(rows, 1).at(3), QStringLiteral("changed"));
    QCOMPARE(int(rows.rows().size()), 8); // 8 hidden, 5 shown, 7 hidden, the end
    QCOMPARE(rows.rowOfLine(0, 4), 0);
    AlignedSideModel model(rows, 0);
    QVERIFY(model.isLineShown(9) && !model.isLineShown(4));
    filter.expanded.insert(0);
    rows.setRows(comparisonRows(*comparison, filter, left, right), true);
    QCOMPARE(int(rows.rows().size()), 15);
}

QTEST_GUILESS_MAIN(TestTextDocument)
#include "test_text_document.moc"
