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

#include "patch/patch_parser.h"
#include "textsearch/find_in_files.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_patch.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

using namespace chrono_compare;

namespace {

QList<PatchFile> parsed(const char* patch)
{
    return parsePatch(QString::fromLatin1(patch).split(QLatin1Char('\n')));
}

} // namespace

class TestPatch : public QObject
{
    Q_OBJECT

private slots:
    // The same change in the three formats.
    void everyFormatIsRead_data()
    {
        QTest::addColumn<QString>("patch");
        QTest::newRow("unified") << "--- left/a.txt\t2026-11-25 03:02:54 +0100\n+++ right/a.txt\t2026-11-25\n"
                                    "@@ -2,3 +2,4 @@ in some function\n same\n-old\n+new\n+more\n end\n";
        QTest::newRow("context") << "*** left/a.txt\t2026-11-25 03:02:54\n--- right/a.txt\t2026-11-25 03:02:54\n"
                                    "***************\n*** 2,4 ****\n  same\n! old\n  end\n"
                                    "--- 2,5 ----\n  same\n! new\n! more\n  end\n";
        QTest::newRow("git") << "diff --git a/left/a.txt b/right/a.txt\nindex 1..2 100644\n--- left/a.txt\n"
                                "+++ right/a.txt\n@@ -2,3 +2,4 @@\n same\n-old\n+new\n+more\n end\n"
                                "\\ No newline at end of file\n";
    }

    void everyFormatIsRead()
    {
        QFETCH(QString, patch);
        const QList<PatchFile> files = parsePatch(patch.split(QLatin1Char('\n')));
        QCOMPARE(files.size(), 1);
        QCOMPARE(files.first().oldName, QStringLiteral("left/a.txt"));
        QCOMPARE(files.first().newName, QStringLiteral("right/a.txt"));
        const PatchSides sides = patchSides(files.first());
        QCOMPARE(sides.left, (QStringList{"same", "old", "end"}));
        QCOMPARE(sides.right, (QStringList{"same", "new", "more", "end"}));
        QCOMPARE(sides.rightNumbers, (QList<int>{2, 3, 4, 5}));
        QCOMPARE(sides.gaps.first().hidden, 1);
    }

    void theNormalFormatIsRead()
    {
        const QList<PatchFile> files = parsed("diff -r one/a.txt two/a.txt\n2c2,3\n< old\n---\n> new\n> more\n5d5\n< gone\n"
                                              "diff -r one/b.txt two/b.txt\n0a1\n> first\n");
        QCOMPARE(files.size(), 2);
        QCOMPARE(files.at(0).newName, QStringLiteral("two/a.txt"));
        const PatchSides sides = patchSides(files.at(0));
        QCOMPARE(sides.left, (QStringList{"old", "gone"}));
        QCOMPARE(sides.leftNumbers, (QList<int>{2, 5}));
        QCOMPARE(sides.right, (QStringList{"new", "more"}));
        QCOMPARE(patchSides(files.at(1)).right, QStringList{"first"});
    }

    void aContextHunkMayLeaveOutAHalf()
    {
        const QList<PatchFile> files = parsed("*** a\n--- b\n***************\n*** 1,2 ****\n--- 1,3 ----\n  one\n+ added\n  two\n");
        QCOMPARE(files.size(), 1);
        const PatchSides sides = patchSides(files.first());
        QCOMPARE(sides.left, (QStringList{"one", "two"}));
        QCOMPARE(sides.right, (QStringList{"one", "added", "two"}));
    }

    void aDamagedPatchFailsOnlyItself()
    {
        // Cut off, and counts that make no sense.
        const QList<PatchFile> files = parsed("--- a\n+++ b\n@@ -1,99999999 +1,2 @@\n one\n-two\nnonsense\n"
                                              "--- c\n+++ d\n@@ -1 +1 @@\n-x\n+y\n@@ -99999999999999999999 +1 @@");
        QCOMPARE(files.size(), 2);
        QCOMPARE(patchSides(files.at(0)).left, (QStringList{"one", "two"}));
        QCOMPARE(patchSides(files.at(1)).right, QStringList{"y"});
        QVERIFY(parsed("no patch at all\n").isEmpty());
    }

    void filesAreSearched()
    {
        const QTemporaryDir folder;
        const auto write = [&folder](const char* name, const QByteArray& bytes) {
            const QString path = folder.filePath(QString::fromLatin1(name));
            QDir().mkpath(QFileInfo(path).path());
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(bytes);
        };
        write("a.txt", "one\nsay needle here\n");
        write("sub/b.txt", "Needle\n");
        write("sub/c.log", "needle\n");
        write("binary.txt", QByteArray("needle\x7f\0\0\0\0\xff\xfe\1\0", 15));
        FindInFiles search;
        QList<FoundLine> lines;
        connect(&search, &FindInFiles::found, this, [&lines](const QList<FoundLine>& found) { lines += found; });
        QSignalSpy finished(&search, &FindInFiles::finished);
        FindInFilesRequest request{{QStringLiteral("needle")}, folder.path(), QStringLiteral("*.txt"), true};
        search.start(request);
        QVERIFY(finished.wait());
        QCOMPARE(lines.size(), 2);
        std::ranges::sort(lines, {}, &FoundLine::path);
        QCOMPARE(lines.at(0).line, 1);
        QCOMPARE(lines.at(0).column, 4);
        QVERIFY(lines.at(1).path.endsWith(QLatin1String("sub/b.txt")));

        lines.clear();
        request.subfolders = false;
        request.search.matchCase = true;
        search.start(request);
        QVERIFY(finished.wait());
        QCOMPARE(lines.size(), 1);

        QSignalSpy notReadable(&search, &FindInFiles::folderNotReadable);
        request.folder = folder.filePath(QStringLiteral("not-there"));
        search.start(request);
        QVERIFY(finished.wait());
        QCOMPARE(notReadable.size(), 1);

        // Stopped at once.
        search.start(request);
        search.stop();
        QVERIFY(finished.wait());
        QVERIFY(!search.isRunning());
    }
};

QTEST_GUILESS_MAIN(TestPatch)
#include "test_patch.moc"
