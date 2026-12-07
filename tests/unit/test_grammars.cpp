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

#include "formats/built_in_grammars.h"
#include "formats/file_format_list.h"
#include "formats/grammar_building.h"
#include "formats/grammar_classifier.h"
#include "formats/grammar_line_states.h"

#include <QElapsedTimer>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_grammars.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

using namespace chrono_compare;

class TestGrammars : public QObject
{
    Q_OBJECT

private slots:
    void every_built_in_grammar_is_valid();
    void the_usual_elements_are_found_data();
    void the_usual_elements_are_found();
    void a_comment_goes_on_over_lines();
    void page_headings_take_their_lines();
    void a_column_range_wins_from_the_items_below_it();
    void text_with_unreadable_bytes_is_classified();
    void an_edit_goes_through_no_more_lines_than_it_changes();
    void a_long_line_is_classified_at_once();

private:
    // "Keyword:if Number:1" of a whole text, line after line.
    static QString elements(const Grammar& grammar, const QString& text);
};

QString TestGrammars::elements(const Grammar& grammar, const QString& text)
{
    const GrammarClassifier classifier(grammar);
    QStringList result;
    GrammarState state;
    bool first = true;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        const ClassifiedLine classified = classifier.classify(line, state, first);
        for (const GrammarRun& run : classified.runs) {
            const QString name = classifier.elementNames()[run.element];
            if (name != QLatin1String("Identifier") && name != QLatin1String("Operator")) {
                result.append(name + QLatin1Char(':') + line.mid(run.start, run.length));
            }
        }
        state = classified.next;
        first = false;
    }
    return result.join(QLatin1Char(' '));
}

void TestGrammars::every_built_in_grammar_is_valid()
{
    const FileFormatList formats = defaultFileFormats();
    for (const FileFormat& format : formats) {
        for (const GrammarItem& item : format.text.grammar) {
            QVERIFY2(grammarItemProblem(item).isEmpty(),
                     qPrintable(format.name + QLatin1String(": ") + grammarItemProblem(item)));
            QVERIFY(!GrammarClassifier({item}).classify(QString(), {}, true).runs.size());
        }
    }
}

void TestGrammars::the_usual_elements_are_found_data()
{
    QTest::addColumn<QString>("format");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("expected");
    const auto row = [](const char* format, const char* text, const char* expected) {
        QTest::newRow(format) << QString::fromUtf8(format) << QString::fromUtf8(text) << QString::fromUtf8(expected);
    };
    row("c", "#include <a>\nif (iffy) x = 0x1F + 1.5e-3f; // it's\nchar c = '\\''; s = \"a\\\"b\"; r = R\"(a\"b)\";",
        "Compiler Directive:#include Keyword:if Number:0x1F Number:1.5e-3f Comment:// it's Keyword:char String:'\\'' "
        "String:\"a\\\"b\" String:R\"(a\"b)\"");
    row("csharp", "var p = @\"c:\\dir\\\"; int i = 1; // end",
        "Keyword:var String:@\"c:\\dir\\\" Keyword:int Number:1 Comment:// end");
    row("java", "@Override public int f() { return 1; }",
        "Annotation:@Override Keyword:public Keyword:int Keyword:return Number:1");
    row("javascript", "const r = /[/\"]+/g, d = a / b; // x\n`a\n${b}` 'c'",
        "Keyword:const Regular Expression:/[/\"]+/g Comment:// x String:`a String:${b}` String:'c'");
    row("python", "def f(): # it's\n    '''a\n    b''' + r\"c\"",
        "Keyword:def Comment:# it's String:'''a String:    b''' String:\"c\"");
    row("html", "<!-- a\nb --><p class=\"x y\">don't &amp;</p>",
        "Comment:<!-- a Comment:b --> Tag:<p Attribute:class String:\"x y\" Tag:> Entity:&amp; Tag:</p Tag:>");
    row("xml", "<?xml version=\"1.0\"?><a b='c'>it's</a>",
        "Processing Instruction:<?xml version=\"1.0\"?> Tag:<a Attribute:b String:'c' Tag:> Tag:</a Tag:>");
    row("css", "/* a */ .box { color: #ff0000; width: 10px; }",
        "Comment:/* a */ Selector:.box Property:color Color:#ff0000 Property:width Number:10px");
    row("sql", "Select 'it''s' from t -- all", "Keyword:Select String:'it''s' Keyword:from Comment:-- all");
    row("shell", "if [ $# -gt 0 ]; then echo \"$1 # no\" # yes\nfi",
        "Keyword:if Variable:$# Number:0 Keyword:then Keyword:echo String:\"$1 # no\" Comment:# yes Keyword:fi");
    row("batch", "@echo off\nREM it's\nset A=%PATH%\n:end", "Keyword:echo Comment:REM it's Keyword:set Variable:%PATH% Label::end");
    row("ini", "; note\n[Main]\nname = 12", "Comment:; note Section:[Main] Key:name Number:12");
    row("json", "{\"a\": [true, -1.5, \"b\"]}", "Key:\"a\" Keyword:true Number:-1.5 String:\"b\"");
    row("markdown", "# Title\nsome `code` and **bold**\n```\n# no\n```",
        "Heading:# Title Code:`code` Strong:**bold** Code:``` Code:# no Code:```");
    row("php", "<?php echo \"a\"; # b\n$x = 1;", "Tag:<?php Keyword:echo String:\"a\" Comment:# b Variable:$x Number:1");
    row("perl", "my $x =~ /a#b/; # c", "Keyword:my Variable:$x Regular Expression:/a#b/ Comment:# c");
    row("ruby", "def f; @a = :b; end # c", "Keyword:def Variable:@a Symbol::b Keyword:end Comment:# c");
    row("pascal", "Begin s := 'it''s'; { a\nb } END.", "Keyword:Begin String:'it''s' Comment:{ a Comment:b } Keyword:END");
    row("visualbasic", "Dim s = \"a\"\"b\" ' it's", "Keyword:Dim String:\"a\"\"b\" Comment:' it's");
    row("yaml", "name: it's # note\non: [1, true]", "Key:name Comment:# note Key:on Number:1 Keyword:true");
    row("cmake", "set(A \"${B}\") # c", "Keyword:set String:\"${B}\" Comment:# c");
    row("make", "all: main.o\n\t$(CC) -o $@", "Target:all Variable:$(CC) Variable:$@");
}

void TestGrammars::the_usual_elements_are_found()
{
    QFETCH(QString, format);
    QFETCH(QString, text);
    QFETCH(QString, expected);
    const std::optional<FileFormat> found = defaultFileFormat(QStringLiteral("builtin.") + format);
    QVERIFY(found);
    QCOMPARE(elements(found->text.grammar, text), expected);
}

void TestGrammars::a_comment_goes_on_over_lines()
{
    QCOMPARE(elements(cGrammar(), QStringLiteral("int a; /* one\n\ntwo */ int b;")),
             QStringLiteral("Keyword:int Comment:/* one Comment:two */ Keyword:int"));
}

void TestGrammars::page_headings_take_their_lines()
{
    GrammarItem heading;
    heading.element = QStringLiteral("Heading");
    heading.kind = GrammarItemKind::Lines;
    heading.text = QStringLiteral("\f");
    heading.lineCount = 2;
    heading.orFirstLine = true;
    QCOMPARE(elements({heading}, QStringLiteral("Report\nPage 1\ntext\n\fReport\nPage 2\ntext")),
             QStringLiteral("Heading:Report Heading:Page 1 Heading:\fReport Heading:Page 2"));
}

void TestGrammars::a_column_range_wins_from_the_items_below_it()
{
    QCOMPARE(elements(cobolGrammar(), QStringLiteral("00010'* it's a note\n000200 MOVE 'A' TO B.")),
             QStringLiteral("Sequence Number:00010' Comment:* it's a note Sequence Number:000200 Keyword:MOVE "
                            "String:'A' Keyword:TO"));
}

void TestGrammars::text_with_unreadable_bytes_is_classified()
{
    const QString line = QStringLiteral("// caf") + QChar(0xDCE9) + QStringLiteral("!");
    QCOMPARE(elements(cGrammar(), line), QStringLiteral("Comment:") + line);
    QCOMPARE(elements(pythonGrammar(), QChar(0xDCE9) + QStringLiteral(" = 12")), QStringLiteral("Number:12"));
}

void TestGrammars::an_edit_goes_through_no_more_lines_than_it_changes()
{
    QStringList lines;
    for (int line = 0; line < 10'000; ++line) {
        lines.append(QStringLiteral("int value%1 = 0; // note").arg(line));
    }
    const auto classifier = std::make_shared<const GrammarClassifier>(cGrammar());
    GrammarLineStates states(classifier, [&lines](qsizetype line) { return lines[line]; });
    QVERIFY(states.prepare(9'999));
    const qsizetype before = states.linesGoneThrough();

    lines[100] = QStringLiteral("int changed;");
    states.linesChanged(100, 1, 1);
    lines.insert(0, QStringLiteral("// first"));
    states.linesChanged(0, 0, 1);
    lines.removeAt(500);
    states.linesChanged(500, 1, 0);
    states.prepare(lines.size() - 1);
    QVERIFY(states.linesGoneThrough() - before < 1000);

    // Opening a comment changes every line up to its end.
    lines[50] = QStringLiteral("/*");
    lines[60] = QStringLiteral("text */");
    states.linesChanged(50, 1, 1);
    states.linesChanged(60, 1, 1);
    const GrammarRun run = states.classify(55).runs.front();
    QCOMPARE(classifier->elementNames()[run.element], QStringLiteral("Comment"));
    QCOMPARE(classifier->elementNames()[states.classify(61).runs.front().element], QStringLiteral("Keyword"));
    QCOMPARE(states.classify(9'000).runs, classifier->classify(lines[9'000], {}, false).runs);
}

void TestGrammars::a_long_line_is_classified_at_once()
{
    // A minified script, as they are found on every web site.
    const QString line = QStringLiteral("var a=function(b){return b?\"x\\\"y\":c/d+1};").repeated(5000);
    const GrammarClassifier classifier(javaScriptGrammar());
    QElapsedTimer timer;
    timer.start();
    QVERIFY(classifier.classify(line, {}, true).runs.size() > 50'000);
    QVERIFY(timer.elapsed() < 3000);
}

QTEST_GUILESS_MAIN(TestGrammars)
#include "test_grammars.moc"
