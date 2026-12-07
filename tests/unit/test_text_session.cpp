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

#include "folders/job_token.h"
#include "folders/local_folder_source.h"
#include "formats/file_format_library.h"
#include "textcompare/copy_lines.h"
#include "textcompare/text_comparison_runner.h"
#include "textcompare/text_rules_comparer.h"
#include "textcompare/text_side_file.h"
#include "textdocument/comparison_rows.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_text_session.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Merges by the formats of each side
// v0.0.12: Initial release

using namespace chrono_compare;

namespace {

TextLines lines(const QString& text)
{
    LineSplitter splitter(0, false);
    splitter.feed(text);
    splitter.finish();
    return splitter.takeLines();
}

QString contents(const TextDocument& document)
{
    return document.text({{0, 0}, document.end()});
}

void writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
}

FileFormat formatNamed(const char* id)
{
    return defaultFileFormat(QStringLiteral("builtin.") + QLatin1String(id)).value_or(FileFormat{});
}

TextComparison compared(const TextDocument& left, const TextDocument& right)
{
    return *TextComparison::compare(comparedText(left), comparedText(right), {});
}

QList<std::array<int, 3>> rowsOf(const TextComparison& comparison)
{
    QList<std::array<int, 3>> rows;
    for (const ComparisonRow& row : comparison.rows()) {
        rows.append({row.left, row.right, int(row.kind)});
    }
    return rows;
}

// Two documents and the runner that follows them.
struct Running
{
    Running(const QString& leftText, const QString& rightText, const TextSessionSettings& settings = {},
            const FileFormat& format = {})
    {
        left.setLines(lines(leftText));
        right.setLines(lines(rightText));
        rules = std::make_shared<const TextCompareRules>(settings, format, format);
        runner.compare(rules);
        QVERIFY(QTest::qWaitFor([this] { return runner.isCurrent(); }));
    }
    void wait() { QVERIFY(QTest::qWaitFor([this] { return runner.isCurrent(); })); }
    DifferenceKind kind(int row) const { return runner.comparison()->rows()[size_t(row)].kind; }

    TextDocument left;
    TextDocument right;
    TextComparisonRunner runner{left, right};
    std::shared_ptr<const TextCompareRules> rules;
};

} // namespace

class TestTextSession : public QObject
{
    Q_OBJECT

private slots:
    void settingsSurviveJson()
    {
        TextSessionSettings settings;
        settings.sides[1] = {QStringLiteral("builtin.c"), QStringLiteral("UTF-16LE"), true};
        settings.rightFormatSameAsLeft = false;
        settings.trailingWhitespace = true;
        settings.unimportantElements = {QStringLiteral("Comment")};
        settings.unimportantTexts = {{QStringLiteral("\\d+"), true, false}};
        settings.alignment.method = AlignmentMethod::Patience;
        settings.replacements = {{QStringLiteral("a"), QStringLiteral("b"), true, false, false, ReplacementSide::Right}};
        QVariantMap map{{QStringLiteral("other"), 1}};
        settings.store(map);
        const QByteArray json = QJsonDocument(QJsonObject::fromVariantMap(map)).toJson();
        const QVariantMap read = QJsonDocument::fromJson(json).object().toVariantMap();
        QCOMPARE(read.value(QStringLiteral("other")).toInt(), 1);
        const TextSessionSettings again = TextSessionSettings::fromMap(read);
        QCOMPARE(again.sides[1], settings.sides[1]);
        QVERIFY(!again.rightFormatSameAsLeft);
        QVERIFY(again.trailingWhitespace);
        QCOMPARE(again.unimportantElements, settings.unimportantElements);
        QCOMPARE(again.unimportantTexts, settings.unimportantTexts);
        QCOMPARE(again.alignment.method, AlignmentMethod::Patience);
        QCOMPARE(again.replacements.size(), 1);
        QCOMPARE(again.replacements.first().side, ReplacementSide::Right);
    }

    void commentsAndTextsCanBeUnimportant()
    {
        TextSessionSettings settings;
        settings.unimportantElements = {QStringLiteral("Comment")};
        settings.unimportantTexts = {{QStringLiteral("build \\d+"), true, false}};
        const Running running(QStringLiteral("int a; // one\nx = \"build 12\";\nint b;\n"),
                              QStringLiteral("int a; // two\nx = \"build 345\";\nint c;\n"), settings,
                              formatNamed("c"));
        QCOMPARE(running.kind(0), DifferenceKind::Unimportant);
        QCOMPARE(running.kind(1), DifferenceKind::Unimportant);
        QCOMPARE(running.kind(2), DifferenceKind::Important);
    }

    void editsAreFollowed()
    {
        TextSessionSettings settings;
        settings.unimportantElements = {QStringLiteral("Comment")};
        Running running(QStringLiteral("one\ntwo\nthree\nfour\n"), QStringLiteral("one\ntwo\n3\nfour\n"), settings,
                        formatNamed("c"));
        // Several edits before the comparison catches up, on both sides.
        running.left.replace({{0, 0}, {0, 0}}, QStringLiteral("new\nlines\n"));
        running.right.replace({{3, 0}, {4, 0}}, QString());
        running.left.replace({{5, 0}, {5, 4}}, QStringLiteral("4"));
        // A comment that is opened changes what the lines below it count as.
        running.left.replace({{2, 0}, {2, 0}}, QStringLiteral("/*"));
        QVERIFY(!running.runner.isCurrent());
        running.wait();
        Running whole(contents(running.left), contents(running.right), settings, formatNamed("c"));
        QCOMPARE(rowsOf(*running.runner.comparison()), rowsOf(*whole.runner.comparison()));
        QCOMPARE(running.runner.analyzed(CompareSide::Left).states->size(), size_t(running.left.fileLineCount()) + 1);
    }

    void marksMoveWithTheText()
    {
        Running running(QStringLiteral("a\nb\nc\n"), QStringLiteral("a\nX\nc\n"));
        running.runner.setIgnored(CompareSide::Left, 1, 1, true);
        running.wait();
        QVERIFY(running.runner.comparison()->rows()[1].ignored);
        running.left.replace({{0, 0}, {0, 0}}, QStringLiteral("first\n"));
        running.wait();
        QCOMPARE(running.runner.ignoredLines(CompareSide::Left), QSet<int>{2});
        QVERIFY(running.runner.comparison()->rows()[2].ignored);
    }

    void sectionsAreCopied_data()
    {
        QTest::addColumn<QString>("left");
        QTest::addColumn<QString>("right");
        QTest::newRow("changed line") << "a\nb\nc\n" << "a\nX\nc\n";
        QTest::newRow("lines missing") << "a\nb\nc\nd\n" << "a\nd\n";
        QTest::newRow("lines too many") << "a\nd\n" << "a\nb\nc\nd\n";
        QTest::newRow("behind a last line without an ending") << "a\nb\n" << "a";
        QTest::newRow("the source's last line has no ending") << "a\nb" << "a\n";
        QTest::newRow("into an empty file") << "a\nb\n" << "";
        QTest::newRow("from an empty file") << "" << "a\nb";
    }

    void sectionsAreCopied()
    {
        QFETCH(QString, left);
        QFETCH(QString, right);
        TextDocument from;
        TextDocument to;
        from.setLines(lines(left));
        to.setLines(lines(right));
        const TextComparison comparison = compared(from, to);
        QVERIFY(copyRows(comparison, CompareSide::Left, {{0, int(comparison.rows().size())}}, from, to));
        QCOMPARE(contents(to), left);
        to.undo();
        QCOMPARE(contents(to), right);
    }

    void copiedLinesGetTheLineEndingOfTheirFile()
    {
        TextDocument from;
        TextDocument to;
        from.setLines(lines(QStringLiteral("a\nb\n")));
        to.setLines(lines(QStringLiteral("a\r\nX\r\n")));
        QVERIFY(copyRows(compared(from, to), CompareSide::Left, {{1, 1}}, from, to));
        QCOMPARE(to.line(1), QStringLiteral("b"));
        QCOMPARE(to.ending(1), LineEnding::CarriageReturnLineFeed);
    }

    void filesAreReadAndSaved()
    {
        const QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("a.txt"));
        writeFile(path, "h\xe9llo\r\nworld");
        const TextSideFile read = loadTextSide({.path = path, .format = formatNamed("everything-else.text")});
        QVERIFY(read.error.ok());
        QVERIFY(read.exists);
        TextSaveOptions options;
        options.encoding = read.text.encoding;
        options.encodingWhenRead = read.text.encoding.name;
        options.expected = read.stamp;
        QVERIFY(saveTextSide(path, {}, read.text.lines, options).ok());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("h\xe9llo\r\nworld"));

        const TextSideFile missing = loadTextSide({.path = folder.filePath(QStringLiteral("missing.txt"))});
        QVERIFY(missing.error.ok());
        QVERIFY(!missing.exists);
        QVERIFY(!loadTextSide({.path = folder.path()}).error.ok());
    }

    void convertedFilesAreConvertedBack()
    {
        const QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("a.up"));
        writeFile(path, "ABC\n");
        FileFormat format;
        format.conversion.method = FormatConversion::Method::ExternalProgram;
        format.conversion.loading = QStringLiteral("sh -c \"tr A-Z a-z < '%s' > '%t'\"");
        format.conversion.saving = QStringLiteral("sh -c \"tr a-z A-Z < '%s' > '%t'\"");
        const TextSideFile read = loadTextSide({.path = path, .format = format});
        QVERIFY2(read.error.ok(), qPrintable(read.error.reason));
        QCOMPARE(read.text.lines.at(0).text, QStringLiteral("abc"));
        TextSaveOptions options;
        options.encoding = read.text.encoding;
        options.expected = read.stamp;
        QVERIFY(saveTextSide(path, format, lines(QStringLiteral("xyz\n")), options).ok());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("XYZ\n"));

        // A conversion that fails leaves the file as it was.
        format.conversion.saving = QStringLiteral("false");
        options.expected.reset();
        QVERIFY(!saveTextSide(path, format, lines(QStringLiteral("lost\n")), options).ok());
        file.close();
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("XYZ\n"));
    }

    void foldersCompareByTheRules()
    {
        const QTemporaryDir folder;
        writeFile(folder.filePath(QStringLiteral("a.txt")), "one\ntwo\n");
        writeFile(folder.filePath(QStringLiteral("endings.txt")), "one\r\ntwo\r\n");
        writeFile(folder.filePath(QStringLiteral("spaces.txt")), "  one\ntwo\n");
        writeFile(folder.filePath(QStringLiteral("other.txt")), "one\n2\n");
        writeFile(folder.filePath(QStringLiteral("end.txt")), "one\ntwo\nthree\n");
        writeFile(folder.filePath(QStringLiteral("binary.dat")), QByteArray("\x7f" "ELF\2\1\1\0\0\0\0\xff\xfe", 13));
        const auto rules = makeTextRulesComparer([] { return FileFormatLibrary::instance().finder(); });
        const auto source = std::make_shared<folders::LocalFolderSource>(folder.path());
        const folders::JobToken token;
        const auto file = [&source](const char* name) {
            folders::ContentFile content{source, name, {}};
            content.entry.name = QString::fromLatin1(name);
            return content;
        };
        const auto result = [&](const char* first, const char* second) {
            return rules->compare(file(first), file(second), token).result;
        };
        QCOMPARE(result("a.txt", "endings.txt"), folders::ContentResult::RulesSame);
        QCOMPARE(result("a.txt", "spaces.txt"), folders::ContentResult::Unimportant);
        QCOMPARE(result("a.txt", "other.txt"), folders::ContentResult::Important);
        QCOMPARE(result("binary.dat", "a.txt"), folders::ContentResult::NotCompared);
        QCOMPARE(result("a.txt", "missing.txt"), folders::ContentResult::Error);
        QCOMPARE(rules->canMerge(file("other.txt"), file("a.txt"), file("a.txt"), token), std::optional(true));
        // Each side by its own format: what is a comment in the one is none in the other.
        TextSessionSettings comments;
        comments.unimportantElements = {QStringLiteral("Comment")};
        writeFile(folder.filePath(QStringLiteral("base.txt")), "x\n# one\ny\n");
        writeFile(folder.filePath(QStringLiteral("left.py")), "x\n# two\ny\n");
        writeFile(folder.filePath(QStringLiteral("right.txt")), "x\n# three\ny\n");
        const auto byComments
            = makeTextRulesComparer([] { return FileFormatLibrary::instance().finder(); }, comments);
        QCOMPARE(byComments->canMerge(file("left.py"), file("base.txt"), file("right.txt"), token),
                 std::optional(false));
        QCOMPARE(rules->canMerge(file("other.txt"), file("a.txt"), file("end.txt"), token), std::optional(false));
    }
};

QTEST_GUILESS_MAIN(TestTextSession)
#include "test_text_session.moc"
