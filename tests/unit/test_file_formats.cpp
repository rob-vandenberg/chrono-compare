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

#include "formats/external_conversion.h"
#include "formats/file_format_list.h"
#include "formats/file_format_store.h"
#include "formats/format_line_weight.h"

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include <thread>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// test_file_formats.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

using namespace chrono_compare;

class TestFileFormats : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void the_format_follows_from_the_name();
    void the_order_and_the_checkboxes_decide();
    void masks_work_as_documented();
    void changes_are_kept_and_removed_formats_stay_away();
    void a_damaged_file_is_kept_before_it_is_replaced();
    void an_unwritable_folder_gives_an_error();
    void a_line_weight_finds_its_lines();
    void a_conversion_replaces_the_placeholders();
    void a_failing_conversion_says_why();
    void a_conversion_is_cancelled_and_timed_out();

private:
    QString place(const QString& name) const { return m_folder->filePath(name); }
    QString write(const QString& name, const QByteArray& bytes) const;
    static QByteArray bytesOf(const QString& path);

    std::unique_ptr<QTemporaryDir> m_folder;
};

void TestFileFormats::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
}

QString TestFileFormats::write(const QString& name, const QByteArray& bytes) const
{
    QFile file(place(name));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? place(name) : QString();
}

QByteArray TestFileFormats::bytesOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("unreadable");
}

void TestFileFormats::the_format_follows_from_the_name()
{
    const FileFormatFinder finder(defaultFileFormats());
    const auto idOf = [&finder](const char* path, std::optional<FileFormatKind> kind = {}) {
        return finder.find(QString::fromUtf8(path), kind).value_or(FileFormat()).id;
    };
    QCOMPARE(idOf("/a.b/main.CPP"), QStringLiteral("builtin.c"));
    QCOMPARE(idOf("/src/CMakeLists.txt"), QStringLiteral("builtin.cmake"));
    QCOMPARE(idOf("Makefile"), QStringLiteral("builtin.make"));
    QCOMPARE(idOf("libc.so.6"), QStringLiteral("builtin.executable"));
    QCOMPARE(idOf("photo.JPG"), QStringLiteral("builtin.picture"));
    QCOMPARE(idOf("README"), QStringLiteral("builtin.everything-else.text"));
    QCOMPARE(idOf("photo.jpg", FileFormatKind::Hex), QStringLiteral("builtin.everything-else.hex"));

    const FileFormatFinder::Pair pair = finder.findForPair(QString(), QStringLiteral("a.py"));
    QCOMPARE(pair.left->id, QStringLiteral("builtin.python"));
    QCOMPARE(pair.right->id, QStringLiteral("builtin.python"));
}

void TestFileFormats::the_order_and_the_checkboxes_decide()
{
    FileFormatList formats = defaultFileFormats();
    FileFormat own;
    own.id = newFileFormatId();
    own.name = QStringLiteral("My sources");
    own.mask = QStringLiteral("*.*");
    formats.prepend(own);
    QCOMPARE(FileFormatFinder(formats).find(QStringLiteral("a.cpp"))->id, own.id);
    QVERIFY(isFileFormatHidden(formats, 1));
    QCOMPARE(FileFormatFinder(formats, {{own.id, false}}).find(QStringLiteral("a.cpp"))->id,
             QStringLiteral("builtin.c"));
    formats[0].enabled = false;
    QCOMPARE(FileFormatFinder(formats).find(QStringLiteral("a.cpp"))->id, QStringLiteral("builtin.c"));
    QVERIFY(!isFileFormatHidden(formats, 1));
}

void TestFileFormats::masks_work_as_documented()
{
    QVERIFY(FormatMask(QStringLiteral("*.*")).matches(QStringLiteral("README")));
    QVERIFY(FormatMask(QStringLiteral("*.")).matches(QStringLiteral("README")));
    QVERIFY(!FormatMask(QStringLiteral("*.")).matches(QStringLiteral("README.md")));
    QVERIFY(FormatMask(QStringLiteral("*.txt;a?[!0-9].log")).matches(QStringLiteral("/x/abc.log")));
    QVERIFY(!FormatMask(QStringLiteral("a?[!0-9].log")).matches(QStringLiteral("ab1.log")));
    QVERIFY(FormatMask(QStringLiteral("[[]x].txt")).matches(QStringLiteral("[x].txt")));
    QVERIFY(FormatMask(QStringLiteral("include\\*.h")).matches(QStringLiteral("/usr/include/a.h")));
    QVERIFY(!FormatMask(QStringLiteral("include\\*.h")).matches(QStringLiteral("/usr/a.h")));
    QVERIFY(!FormatMask(QStringLiteral("*.js;-*.min.js")).matches(QStringLiteral("a.min.js")));
    QVERIFY(!FormatMask(QString()).matches(QStringLiteral("a.txt")));
}

void TestFileFormats::changes_are_kept_and_removed_formats_stay_away()
{
    const QString settings = place(QStringLiteral("settings"));
    FileFormatList formats = loadFileFormats(settings).formats;
    QCOMPARE(formats, defaultFileFormats());

    formats.removeAt(indexOfFileFormat(formats, QStringLiteral("builtin.cobol")));
    formats.move(0, 3);
    formats[0].enabled = false;
    FileFormat& python = formats[indexOfFileFormat(formats, QStringLiteral("builtin.python"))];
    python.text.tabStop = 8;
    python.text.lineWeights = {{QStringLiteral("^def "), true, true, 5}};
    python.conversion.loading = QStringLiteral("convert %s %t");
    FileFormat own = python;
    own.id = newFileFormatId();
    own.name = QStringLiteral("My Python");
    formats.prepend(own);
    QVERIFY(saveFileFormats(settings, formats).ok());

    const StoredFileFormats stored = loadFileFormats(settings);
    QVERIFY(stored.error.ok());
    QCOMPARE(stored.formats, formats);
}

void TestFileFormats::a_damaged_file_is_kept_before_it_is_replaced()
{
    const QByteArray damaged = "{\"formats\": [ {\"id\": \"x";
    const QString path = write(QStringLiteral("file-formats.json"), damaged);
    const StoredFileFormats stored = loadFileFormats(m_folder->path());
    QVERIFY(!stored.error.ok());
    QCOMPARE(stored.formats, defaultFileFormats());
    QVERIFY(saveFileFormats(m_folder->path(), stored.formats).ok());
    QCOMPARE(bytesOf(path + QStringLiteral(".damaged")), damaged);
    QVERIFY(loadFileFormats(m_folder->path()).error.ok());
}

void TestFileFormats::an_unwritable_folder_gives_an_error()
{
    if (::geteuid() == 0) {
        QSKIP("root may write everywhere");
    }
    QVERIFY(saveFileFormats(m_folder->path(), defaultFileFormats()).ok());
    const QByteArray before = bytesOf(fileFormatsPath(m_folder->path()));
    QVERIFY(QFile::setPermissions(m_folder->path(), QFile::ReadOwner | QFile::ExeOwner));
    const FileError error = saveFileFormats(m_folder->path(), {});
    QVERIFY(QFile::setPermissions(m_folder->path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    QCOMPARE(error.kind, FileErrorKind::PermissionDenied);
    QVERIFY(!error.reason.isEmpty());
    QCOMPARE(bytesOf(fileFormatsPath(m_folder->path())), before);
}

void TestFileFormats::a_line_weight_finds_its_lines()
{
    const FormatLineWeigher weigher({{QStringLiteral("procedure"), false, false, 2},
                                     {QStringLiteral("^class\\b"), true, true, 7}});
    QCOMPARE(weigher.weightOf(QStringLiteral("PROCEDURE Run;")), 2);
    QCOMPARE(weigher.weightOf(QStringLiteral("class A; // procedure")), 7);
    QCOMPARE(weigher.weightOf(QStringLiteral("begin")), 0);
}

void TestFileFormats::a_conversion_replaces_the_placeholders()
{
    ConversionRequest request;
    request.sourceFile = write(QStringLiteral("a file; with 100%t.txt"), "b\na\n");
    request.commandLine = defaultFileFormat(QStringLiteral("builtin.sorted"))->conversion.loading;
    QString path;
    {
        const FileResult<ConvertedFile> result = startConversion(request).takeResult();
        QVERIFY2(result.ok(), qPrintable(result.error.reason));
        path = result.value->path;
        QCOMPARE(bytesOf(path), QByteArray("a\nb\n"));
        QCOMPARE(bytesOf(request.sourceFile), QByteArray("b\na\n"));
    }
    QVERIFY(!QFileInfo::exists(path));
}

void TestFileFormats::a_failing_conversion_says_why()
{
    ConversionRequest request;
    request.sourceFile = write(QStringLiteral("a.txt"), "a");
    request.commandLine = QStringLiteral("this-program-is-not-there %s %t");
    QVERIFY(runConversion(request).error.reason.contains(QStringLiteral("this-program-is-not-there")));
    request.commandLine = QStringLiteral("sh -c \"echo not a document; exit 3\"");
    QVERIFY(runConversion(request).error.reason.contains(QStringLiteral("not a document")));
    request.commandLine = QStringLiteral("touch %t");
    QVERIFY(!runConversion(request).ok());
    request.sourceFile = place(QStringLiteral("missing.txt"));
    QCOMPARE(runConversion(request).error.kind, FileErrorKind::NotFound);
}

void TestFileFormats::a_conversion_is_cancelled_and_timed_out()
{
    ConversionRequest request;
    request.sourceFile = write(QStringLiteral("a.txt"), "a");
    request.commandLine = QStringLiteral("sh -c \"sleep 60; cp %s %t\"");
    std::stop_source stop;
    std::jthread canceller([&stop] {
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        stop.request_stop();
    });
    QCOMPARE(runConversion(request, stop.get_token()).error.kind, FileErrorKind::Cancelled);
    request.timeout = std::chrono::milliseconds(150);
    QCOMPARE(runConversion(request).error.kind, FileErrorKind::Other);
}

QTEST_GUILESS_MAIN(TestFileFormats)
#include "test_file_formats.moc"
