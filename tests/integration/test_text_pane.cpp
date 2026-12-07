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

#include "app_setup.h"
#include "text/comparison_decorator.h"
#include "text/find_panel.h"
#include "text/go_to_dialog.h"
#include "text/line_details_view.h"
#include "text/text_pane.h"
#include "text/text_pane_link.h"
#include "text/text_pane_status.h"
#include "text/thumbnail_widget.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDropEvent>
#include <QLabel>
#include <QMimeData>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_text_pane.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

using namespace chrono_compare;

namespace {

TextLines lines(const QStringList& texts)
{
    TextLines made;
    for (const QString& text : texts) {
        made.push_back({text, LineEnding::LineFeed});
    }
    return made;
}

QString text(const TextDocument& document)
{
    return document.text({{0, 0}, document.end()});
}

void show(QWidget& widget)
{
    widget.resize(500, 300);
    widget.show();
    QVERIFY(QTest::qWaitForWindowActive(&widget));
    widget.setFocus();
}

// A document in a pane.
struct OnePane
{
    explicit OnePane(const QStringList& content)
    {
        document.setLines(lines(content));
        show(pane);
    }
    QPoint at(int line, int column)
    {
        const TextPosition before = pane.caret();
        pane.setCaret({line, column});
        const QPoint place = pane.caretRectangle().center();
        pane.setCaret(before);
        return place;
    }

    TextDocument document;
    TextPane pane{document};
};

// Two documents compared, beside each other.
struct TwoPanes
{
    TwoPanes(const QStringList& leftLines, const QStringList& rightLines)
    {
        left.setLines(lines(leftLines));
        right.setLines(lines(rightLines));
        rows.addSide(left);
        rows.addSide(right);
        compare({});
        for (TextPane* pane : {&leftPane, &rightPane}) {
            link.add(*pane);
            pane->resize(400, 200);
        }
        leftPane.setDecorator(&leftColors);
        rightPane.setDecorator(&rightColors);
        show(leftPane);
    }
    void compare(const ComparisonRowFilter& filter)
    {
        const auto result = TextComparison::compare(comparedText(left), comparedText(right), {});
        comparison = std::make_shared<const TextComparison>(*result);
        leftColors.setComparison(comparison);
        rightColors.setComparison(comparison);
        rows.setRows(comparisonRows(*comparison, filter, left, right),
                     filter.show != ComparisonRowFilter::Show::All);
    }

    TextDocument left;
    TextDocument right;
    AlignedRows rows;
    std::shared_ptr<const TextComparison> comparison;
    AlignedSideModel leftModel{rows, 0};
    AlignedSideModel rightModel{rows, 1};
    ComparisonDecorator leftColors{rows, CompareSide::Left};
    ComparisonDecorator rightColors{rows, CompareSide::Right};
    TextPaneLink link;
    TextPane leftPane{left, &leftModel};
    TextPane rightPane{right, &rightModel};
};

} // namespace

class TestTextPane : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void typing_enter_backspace_and_undo();
    void overwrite_and_read_only();
    void words_lines_and_pages_by_keyboard();
    void the_mouse_selects_words_and_lines();
    void cut_copy_paste_and_drop();
    void a_block_is_typed_deleted_and_pasted();
    void wrapped_lines_are_walked_part_by_part();
    void zoom_and_a_very_long_line();
    void panes_scroll_and_move_together();
    void typing_in_a_gap_makes_a_line();
    void hidden_lines_are_never_deleted_with_the_shown_ones();
    void gutter_buttons_and_collapsed_rows_are_clicked();
    void find_panel_finds_in_both_sides_and_replaces();
    void go_to_and_bookmarks();
    void line_details_edit_the_line();
    void thumbnail_click_goes_to_the_row();
    void a_large_file_stays_fast();
};

void TestTextPane::initTestCase()
{
    setUpApplication();
}

void TestTextPane::typing_enter_backspace_and_undo()
{
    OnePane one({QStringLiteral("    first"), QStringLiteral("second")});
    QTest::keyClick(&one.pane, Qt::Key_End);
    QTest::keyClick(&one.pane, Qt::Key_Return);
    QTest::keyClicks(&one.pane, QStringLiteral("new"));
    QCOMPARE(one.document.line(1), QStringLiteral("    new"));
    QTest::keyClick(&one.pane, Qt::Key_Return);
    QTest::keyClick(&one.pane, Qt::Key_Return);
    QTest::keyClicks(&one.pane, QStringLiteral("x"));
    QTest::keyClick(&one.pane, Qt::Key_Left);
    QTest::keyClick(&one.pane, Qt::Key_Backspace);
    QCOMPARE(one.document.line(3), QStringLiteral("x"));
    for (int i = 0; i < 5; ++i) {
        QTest::keyClick(&one.pane, Qt::Key_Z, Qt::ControlModifier);
    }
    QCOMPARE(one.document.line(1), QStringLiteral("    "));
    QTest::keyClick(&one.pane, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(text(one.document), QStringLiteral("    first\nsecond\n"));
    QVERIFY(!one.document.isModified());
    QCOMPARE(one.pane.caret(), (TextPosition{0, 9}));
}

void TestTextPane::overwrite_and_read_only()
{
    OnePane one({QStringLiteral("abc")});
    QTest::keyClick(&one.pane, Qt::Key_Insert);
    QVERIFY(one.pane.isOverwriting());
    QTest::keyClicks(&one.pane, QStringLiteral("XYZW"));
    QCOMPARE(one.document.line(0), QStringLiteral("XYZW"));
    one.pane.setReadOnly(true);
    QTest::keyClicks(&one.pane, QStringLiteral("no"));
    QTest::keyClick(&one.pane, Qt::Key_Delete);
    QTest::keyClick(&one.pane, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(one.document.line(0), QStringLiteral("XYZW"));
}

void TestTextPane::words_lines_and_pages_by_keyboard()
{
    QStringList content{QStringLiteral("one two_2 (three)")};
    for (int i = 1; i < 100; ++i) {
        content.append(QString::number(i));
    }
    OnePane one(content);
    QTest::keyClick(&one.pane, Qt::Key_Right, Qt::ControlModifier);
    QCOMPARE(one.pane.caret().column, 4);
    QTest::keyClick(&one.pane, Qt::Key_Right, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(one.pane.selectedText(), QStringLiteral("two_2 "));
    QTest::keyClick(&one.pane, Qt::Key_Backspace, Qt::ControlModifier);
    QCOMPARE(one.document.line(0), QStringLiteral("one (three)"));
    // Up and down come back to the column.
    QTest::keyClick(&one.pane, Qt::Key_End);
    QTest::keyClick(&one.pane, Qt::Key_Down);
    QCOMPARE(one.pane.caret(), (TextPosition{1, 1}));
    QTest::keyClick(&one.pane, Qt::Key_Up);
    QCOMPARE(one.pane.caret(), (TextPosition{0, 11}));
    QTest::keyClick(&one.pane, Qt::Key_PageDown);
    QVERIFY(one.pane.caret().line > 5);
    QTest::keyClick(&one.pane, Qt::Key_End, Qt::ControlModifier);
    QCOMPARE(one.pane.caret(), one.document.end());
    QVERIFY(one.pane.firstVisibleRow() > 50);
    QTest::keyClick(&one.pane, Qt::Key_Home, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(one.pane.selectedText(), text(one.document));
    QTest::keyClick(&one.pane, Qt::Key_Tab);
    QCOMPARE(one.document.line(0), QStringLiteral("\tone (three)"));
    QTest::keyClick(&one.pane, Qt::Key_Backtab);
    QCOMPARE(one.document.line(0), QStringLiteral("one (three)"));
}

void TestTextPane::the_mouse_selects_words_and_lines()
{
    OnePane one({QStringLiteral("alpha beta gamma"), QStringLiteral("delta")});
    QWidget* area = one.pane.viewport();
    const QPoint beta = one.at(0, 8);
    QTest::mouseClick(area, Qt::LeftButton, {}, beta);
    QCOMPARE(one.pane.caret(), (TextPosition{0, 8}));
    QTest::mouseDClick(area, Qt::LeftButton, {}, beta);
    QCOMPARE(one.pane.selectedText(), QStringLiteral("beta"));
    QTest::mouseClick(area, Qt::LeftButton, {}, beta);
    QCOMPARE(one.pane.selectedText(), QStringLiteral("alpha beta gamma\n"));
    QTest::mouseClick(area, Qt::LeftButton, {}, one.at(0, 2));
    QTest::mouseClick(area, Qt::LeftButton, Qt::ShiftModifier, one.at(1, 3));
    QCOMPARE(one.pane.selectedText(), QStringLiteral("pha beta gamma\ndel"));
    // The gutter selects the line.
    QTest::mouseClick(area, Qt::LeftButton, {}, QPoint(3, one.at(1, 0).y()));
    QCOMPARE(one.pane.selectedText(), QStringLiteral("delta\n"));
}

void TestTextPane::cut_copy_paste_and_drop()
{
    OnePane one({QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("three")});
    one.pane.setSelection({{1, 0}, {2, 0}});
    QTest::keyClick(&one.pane, Qt::Key_X, Qt::ControlModifier);
    QCOMPARE(text(one.document), QStringLiteral("one\nthree\n"));
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("two\n"));
    QTest::keyClick(&one.pane, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(&one.pane, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(text(one.document), QStringLiteral("two\none\nthree\n"));
    QMimeData dropped;
    dropped.setText(QStringLiteral("!"));
    const QPoint place = one.at(1, 3);
    QDragEnterEvent enter(place, Qt::CopyAction, &dropped, Qt::LeftButton, {});
    QApplication::sendEvent(one.pane.viewport(), &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(place, Qt::CopyAction, &dropped, Qt::LeftButton, {});
    QApplication::sendEvent(one.pane.viewport(), &drop);
    QCOMPARE(one.document.line(1), QStringLiteral("one!"));
    QCOMPARE(one.pane.selectedText(), QStringLiteral("!"));
}

void TestTextPane::a_block_is_typed_deleted_and_pasted()
{
    OnePane one({QStringLiteral("abcd"), QStringLiteral("x"), QStringLiteral("efgh")});
    one.pane.setCaret({0, 1});
    QTest::keyClick(&one.pane, Qt::Key_Right, Qt::AltModifier | Qt::ShiftModifier);
    QTest::keyClick(&one.pane, Qt::Key_Right, Qt::AltModifier | Qt::ShiftModifier);
    QTest::keyClick(&one.pane, Qt::Key_Down, Qt::AltModifier | Qt::ShiftModifier);
    QTest::keyClick(&one.pane, Qt::Key_Down, Qt::AltModifier | Qt::ShiftModifier);
    QCOMPARE(one.pane.selectedText(), QStringLiteral("bc\n\nfg"));
    QTest::keyClick(&one.pane, Qt::Key_C, Qt::ControlModifier);
    QTest::keyClick(&one.pane, Qt::Key_Delete);
    QCOMPARE(text(one.document), QStringLiteral("ad\nx\neh\n"));
    QTest::keyClicks(&one.pane, QStringLiteral("--"));
    QCOMPARE(text(one.document), QStringLiteral("a--d\nx--\ne--h\n"));
    one.pane.setCaret({0, 4});
    QTest::keyClick(&one.pane, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(text(one.document), QStringLiteral("a--dbc\nx-- \ne--hfg\n"));
    QTest::keyClick(&one.pane, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(one.document.line(0), QStringLiteral("a--d"));
}

void TestTextPane::wrapped_lines_are_walked_part_by_part()
{
    OnePane one({QStringLiteral("word ").repeated(60), QStringLiteral("next")});
    TextPaneSettings settings = one.pane.settings();
    settings.wordWrap = true;
    one.pane.setSettings(settings);
    QTest::keyClick(&one.pane, Qt::Key_Down);
    QCOMPARE(one.pane.caret().line, 0);
    const int part = one.pane.caret().column;
    QVERIFY(part > 10 && part % 5 == 0);
    QTest::keyClick(&one.pane, Qt::Key_End);
    QVERIFY(one.pane.caret().column > part && one.pane.caret().column < 2 * part);
    QCOMPARE(one.pane.horizontalScrollBar()->maximum(), 0);
    for (int i = 0; i < 20 && one.pane.caret().line == 0; ++i) {
        QTest::keyClick(&one.pane, Qt::Key_Down);
    }
    QCOMPARE(one.pane.caret().line, 1);
}

void TestTextPane::zoom_and_a_very_long_line()
{
    OnePane one({QString(1000000, QLatin1Char('a')) + QChar(0x4e2d), QStringLiteral("אב mixed 中\té")});
    QTest::keyClick(&one.pane, Qt::Key_End);
    QCOMPARE(one.pane.caret().column, 1000001);
    QVERIFY(one.pane.viewport()->rect().contains(one.pane.caretRectangle().center()));
    QTest::keyClicks(&one.pane, QStringLiteral("b"));
    QVERIFY(one.document.line(0).endsWith(QLatin1Char('b')));
    const int before = one.pane.caretRectangle().height();
    one.pane.zoomIn();
    one.pane.zoomIn();
    QVERIFY(one.pane.caretRectangle().height() > before);
    one.pane.resetZoom();
    QCOMPARE(one.pane.caretRectangle().height(), before);
    one.pane.setCaret({1, 0});
    for (int i = 0; i < 3; ++i) {
        QTest::keyClick(&one.pane, Qt::Key_Right);
    }
    QCOMPARE(one.pane.caret(), (TextPosition{1, 3}));
    one.pane.grab();
}

void TestTextPane::panes_scroll_and_move_together()
{
    QStringList content;
    for (int i = 0; i < 200; ++i) {
        content.append(QStringLiteral("line %1").arg(i));
    }
    QStringList other = content;
    other.insert(3, QStringLiteral("only right"));
    TwoPanes two(content, other);
    two.leftPane.setCaret({100, 2});
    QCOMPARE(two.rightPane.caret(), (TextPosition{101, 2}));
    QCOMPARE(two.rightPane.verticalScrollBar()->value(), two.leftPane.verticalScrollBar()->value());
    two.rightPane.verticalScrollBar()->setValue(20);
    QCOMPARE(two.leftPane.firstVisibleRow(), 20);
    // The caret can stand in a gap.
    two.leftPane.setCaret({2, 0});
    QTest::keyClick(&two.leftPane, Qt::Key_Down);
    QCOMPARE(two.leftPane.caretRow(), 3);
    QCOMPARE(two.rightPane.caret().line, 3);
    QTest::keyClick(&two.leftPane, Qt::Key_Down);
    QCOMPARE(two.leftPane.caret().line, 3);
}

void TestTextPane::typing_in_a_gap_makes_a_line()
{
    TwoPanes two({QStringLiteral("a"), QStringLiteral("z")},
                 {QStringLiteral("a"), QStringLiteral("m"), QStringLiteral("z")});
    two.leftPane.setCaretRow(1, 0);
    QTest::keyClicks(&two.leftPane, QStringLiteral("my"));
    QCOMPARE(text(two.left), QStringLiteral("a\nmy\nz\n"));
    QCOMPARE(two.leftPane.caretRow(), 1);
    QCOMPARE(two.rows.rowOfLine(0, 2), 2);
    QTest::keyClick(&two.leftPane, Qt::Key_Z, Qt::ControlModifier);
    QTest::keyClick(&two.leftPane, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(text(two.left), QStringLiteral("a\nz\n"));
}

void TestTextPane::hidden_lines_are_never_deleted_with_the_shown_ones()
{
    QStringList content;
    for (int i = 0; i < 10; ++i) {
        content.append(QString::number(i));
    }
    QStringList other = content;
    other[2] = QStringLiteral("two");
    other[7] = QStringLiteral("seven");
    TwoPanes two(content, other);
    ComparisonRowFilter filter;
    filter.show = ComparisonRowFilter::Show::Differences;
    two.compare(filter);
    QTest::keyClick(&two.leftPane, Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(two.leftPane.selectedText(), QStringLiteral("2\n7\n"));
    QTest::keyClick(&two.leftPane, Qt::Key_Delete);
    QCOMPARE(text(two.left), QStringLiteral("0\n1\n3\n4\n5\n6\n8\n9\n"));
    QTest::keyClick(&two.leftPane, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(text(two.left), content.join(QLatin1Char('\n')) + QLatin1Char('\n'));
    // The caret was in a line that a filter then hides.
    two.leftPane.setCaret({4, 0});
    two.compare(filter);
    QTest::keyClicks(&two.leftPane, QStringLiteral("x"));
    QCOMPARE(two.left.line(4), QStringLiteral("4"));
    QVERIFY(two.left.line(2) == QStringLiteral("x2") || two.left.line(7) == QStringLiteral("x7"));
}

void TestTextPane::gutter_buttons_and_collapsed_rows_are_clicked()
{
    TwoPanes two({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")},
                 {QStringLiteral("a"), QStringLiteral("x"), QStringLiteral("c")});
    QSignalSpy buttons(&two.leftPane, &TextPane::gutterButtonClicked);
    two.leftPane.setCaretRow(1, 0);
    const int y = two.leftPane.caretRectangle().center().y();
    QTest::mouseClick(two.leftPane.viewport(), Qt::LeftButton, {}, QPoint(8, y));
    QCOMPARE(buttons.size(), 1);
    QCOMPARE(buttons.first().first().toInt(), 1);
    ComparisonRowFilter filter;
    filter.show = ComparisonRowFilter::Show::Differences;
    two.compare(filter);
    QSignalSpy collapsed(&two.leftPane, &TextPane::collapsedRowClicked);
    QTest::mouseClick(two.leftPane.viewport(), Qt::LeftButton, {}, QPoint(6, two.leftPane.caretRectangle().height() / 2));
    QCOMPARE(collapsed.size(), 1);
}

void TestTextPane::find_panel_finds_in_both_sides_and_replaces()
{
    TwoPanes two({QStringLiteral("cat"), QStringLiteral("dog"), QStringLiteral("cat")},
                 {QStringLiteral("cat"), QStringLiteral("cat"), QStringLiteral("cat")});
    TextFinder finder;
    finder.addPane(two.leftPane);
    finder.addPane(two.rightPane);
    FindPanel panel(finder, {QStringLiteral("Left"), QStringLiteral("Right")});
    two.leftPane.setCaret({0, 1});
    panel.open(true);
    auto* find = panel.findChildren<QComboBox*>().at(0);
    QCOMPARE(find->currentText(), QStringLiteral("cat"));
    QTest::keyClick(find, Qt::Key_Return);
    QCOMPARE(two.rightPane.selectedText(), QStringLiteral("cat"));
    QCOMPARE(two.rightPane.caret().line, 0);
    QTest::keyClick(find, Qt::Key_Return);
    QCOMPARE(two.rightPane.caret().line, 1);
    QTest::keyClick(find, Qt::Key_Return);
    QCOMPARE(two.leftPane.selection(), (TextSelection{{2, 0}, {2, 3}}));
    auto* replace = panel.findChildren<QComboBox*>().at(1);
    replace->setEditText(QStringLiteral("cow"));
    for (QPushButton* button : panel.findChildren<QPushButton*>()) {
        if (button->text() == QStringLiteral("R&eplace")) {
            button->click();
        }
    }
    QCOMPARE(two.left.line(2), QStringLiteral("cow"));
    QCOMPARE(two.right.line(2), QStringLiteral("cat"));
    find->setEditText(QStringLiteral("bird"));
    QTest::keyClick(find, Qt::Key_Return);
    QVERIFY(panel.findChild<QLabel*>(QStringLiteral("findMessage"))->text().contains(QStringLiteral("bird")));

    finder.setRequest({{QStringLiteral("cat")}, {}, {1}});
    QCOMPARE(finder.selectAll(), 3);
    QCOMPARE(two.rightPane.selectedText(), QStringLiteral("cat\ncat\ncat\n"));
}

void TestTextPane::go_to_and_bookmarks()
{
    QStringList content;
    for (int i = 0; i < 100; ++i) {
        content.append(QStringLiteral("\tline"));
    }
    OnePane one(content);
    LineBookmarks bookmarks(one.document);
    one.pane.setBookmarks(&bookmarks);
    new TextPaneStatus(one.pane);
    GoToDialog dialog(one.pane);
    dialog.findChildren<QSpinBox*>().at(0)->setValue(50);
    dialog.findChildren<QSpinBox*>().at(1)->setValue(11);
    dialog.accept();
    QCOMPARE(one.pane.caret(), (TextPosition{49, 3}));
    one.pane.toggleBookmark(5);
    one.pane.setCaret({0, 0});
    one.pane.goToBookmark(5);
    QCOMPARE(one.pane.caret().line, 49);
    QVERIFY(one.pane.viewport()->rect().contains(one.pane.caretRectangle()));
    one.pane.grab();
}

void TestTextPane::line_details_edit_the_line()
{
    TwoPanes two({QStringLiteral("a"), QStringLiteral("left")}, {QStringLiteral("a"), QStringLiteral("right")});
    LineDetailsView details;
    TextPane& top = details.addSide(two.left, &two.leftColors, {0, QStringLiteral("gutter-line-right")});
    details.addSide(two.right, &two.rightColors, {0, QStringLiteral("gutter-line-left")});
    details.setRulerVisible(true);
    details.resize(500, details.sizeHint().height());
    details.show();
    details.showRow(1, {1, 1});
    QCOMPARE(top.caret().line, 1);
    QTest::keyClick(&top, Qt::Key_End);
    QTest::keyClicks(&top, QStringLiteral("!"));
    QTest::keyClick(&top, Qt::Key_Return);
    QCOMPARE(text(two.left), QStringLiteral("a\nleft!\n"));
    QSignalSpy copies(&details, &LineDetailsView::copyLineClicked);
    QTest::mouseClick(top.viewport(), Qt::LeftButton, {}, QPoint(8, 6));
    QCOMPARE(copies.size(), 1);
    QSignalSpy steps(&details, &LineDetailsView::rowStepRequested);
    QTest::keyClick(&top, Qt::Key_Down);
    QCOMPARE(steps.size(), 1);
    details.grab();
}

void TestTextPane::thumbnail_click_goes_to_the_row()
{
    ThumbnailWidget thumbnail;
    thumbnail.resize(40, 108);
    QList<ThumbnailLine> rows(1000);
    rows[500].kind = DifferenceKind::Important;
    thumbnail.setLines(rows);
    thumbnail.setView(0, 30);
    thumbnail.show();
    QSignalSpy clicks(&thumbnail, &ThumbnailWidget::rowClicked);
    QTest::mouseClick(thumbnail.viewport(), Qt::LeftButton, {}, QPoint(20, 54));
    QCOMPARE(clicks.size(), 1);
    QCOMPARE(clicks.first().first().toInt(), 500);
    thumbnail.grab();
}

void TestTextPane::a_large_file_stays_fast()
{
    QStringList content;
    content.reserve(300000);
    for (int i = 0; i < 300000; ++i) {
        content.append(QStringLiteral("a line of a log file"));
    }
    OnePane one(content);
    one.pane.setCaret({150000, 0});
    QTest::keyClicks(&one.pane, QStringLiteral("typed"));
    QTest::keyClick(&one.pane, Qt::Key_Return);
    QTest::keyClick(&one.pane, Qt::Key_End, Qt::ControlModifier);
    QCOMPARE(one.pane.caret().line, 300001);
    one.pane.grab();
}

QTEST_MAIN(TestTextPane)
#include "test_text_pane.moc"
