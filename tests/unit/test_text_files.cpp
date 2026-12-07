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

#include "files/block_reader.h"
#include "files/text_file_reader.h"
#include "files/text_file_writer.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

#include <csignal>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// test_text_files.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

using namespace chrono_compare;

class TestTextFiles : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void the_encoding_is_detected_and_saved_back_byte_for_byte_data();
    void the_encoding_is_detected_and_saved_back_byte_for_byte();
    void every_line_keeps_its_own_ending();
    void a_chosen_encoding_is_used();
    void a_damaged_byte_survives_saving();
    void characters_across_the_reading_blocks_stay_whole();
    void a_binary_file_is_recognized();
    void what_cannot_be_read_says_why();
    void a_cancelled_read_stops();
    void long_lines_are_broken_and_joined_again();
    void control_z_ends_the_text_and_what_follows_is_kept();
    void the_bytes_of_a_file_are_read_in_blocks();
    void characters_the_encoding_cannot_hold_are_reported_first();
    void a_file_changed_by_another_program_is_not_replaced();
    void saving_keeps_permissions_and_writes_through_a_link();
    void a_read_only_file_is_not_replaced_by_itself();
    void a_failed_write_leaves_the_old_file_whole();
    void a_failed_backup_stops_the_save();
    void conversions_before_saving();

private:
    QString place(const QString& name) const { return m_folder->filePath(name); }
    QString write(const QString& name, const QByteArray& bytes) const;
    static QByteArray bytesOf(const QString& path);
    QStringList names() const { return QDir(m_folder->path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot); }

    std::unique_ptr<QTemporaryDir> m_folder;
};

void TestTextFiles::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
}

QString TestTextFiles::write(const QString& name, const QByteArray& bytes) const
{
    QFile file(place(name));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? place(name) : QString();
}

QByteArray TestTextFiles::bytesOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("unreadable");
}

void TestTextFiles::the_encoding_is_detected_and_saved_back_byte_for_byte_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<QString>("encoding");
    QTest::addColumn<bool>("mark");
    const auto utf16 = [](const QString& text, bool little) {
        QByteArray bytes;
        for (const QChar unit : text) {
            bytes.append(char(little ? unit.cell() : unit.row()));
            bytes.append(char(little ? unit.row() : unit.cell()));
        }
        return bytes;
    };
    const QString text = QStringLiteral("Grüße 你好 😀\r\nsecond\r\n");
    QTest::newRow("plain") << QByteArray("one\ntwo\n") << "UTF-8" << false;
    QTest::newRow("empty") << QByteArray() << "UTF-8" << false;
    QTest::newRow("UTF-8") << text.toUtf8() << "UTF-8" << false;
    QTest::newRow("UTF-8 with mark") << "\xEF\xBB\xBF" + text.toUtf8() << "UTF-8" << true;
    QTest::newRow("UTF-16LE with mark") << "\xFF\xFE" + utf16(text, true) << "UTF-16LE" << true;
    QTest::newRow("UTF-16BE with mark") << "\xFE\xFF" + utf16(text, false) << "UTF-16BE" << true;
    QTest::newRow("UTF-16LE") << utf16(text, true) << "UTF-16LE" << false;
    QTest::newRow("UTF-16BE") << utf16(text, false) << "UTF-16BE" << false;
    QTest::newRow("Windows-1252") << QByteArray("caf\xE9 \x80 5\r\n") << "WINDOWS-1252" << false;
}

void TestTextFiles::the_encoding_is_detected_and_saved_back_byte_for_byte()
{
    QFETCH(QByteArray, bytes);
    QFETCH(QString, encoding);
    QFETCH(bool, mark);
    const QString path = write("a.txt", bytes);
    TextReadOptions reading;
    reading.fallbackEncoding = QStringLiteral("WINDOWS-1252");
    const FileResult<TextFile> file = readTextFile(path, reading);
    QVERIFY2(file.ok(), qPrintable(file.error.reason));
    QCOMPARE(file.value->encoding.name, encoding);
    QCOMPARE(file.value->encoding.byteOrderMark, mark);
    QVERIFY(!file.value->looksBinary);
    QCOMPARE(file.value->keptByteCount, 0);

    TextSaveOptions saving;
    saving.encoding = file.value->encoding;
    const TextSaveResult saved = saveTextFile(place("b.txt"), file.value->lines, saving);
    QVERIFY2(saved.ok(), qPrintable(saved.error.reason));
    QCOMPARE(bytesOf(place("b.txt")), bytes);
}

void TestTextFiles::every_line_keeps_its_own_ending()
{
    const FileResult<TextFile> file = readTextFile(write("a.txt", "unix\nwindows\r\nmac\r\rlast"), {});
    QVERIFY(file.ok());
    const TextLines expected{{"unix", LineEnding::LineFeed},
                             {"windows", LineEnding::CarriageReturnLineFeed},
                             {"mac", LineEnding::CarriageReturn},
                             {"", LineEnding::CarriageReturn},
                             {"last", LineEnding::None}};
    QVERIFY(file.value->lines == expected);
    QVERIFY(hasMixedLineEndings(file.value->lines));
}

void TestTextFiles::a_chosen_encoding_is_used()
{
    TextReadOptions reading;
    reading.encoding = QStringLiteral("ibm850");
    const FileResult<TextFile> file = readTextFile(write("a.txt", "caf\x82"), reading);
    QVERIFY(file.ok());
    QCOMPARE(file.value->lines.front().text, QStringLiteral("café"));
    QCOMPARE(file.value->encoding.name, QStringLiteral("IBM850"));
    reading.encoding = QStringLiteral("no such encoding");
    QCOMPARE(readTextFile(place("a.txt"), reading).error.kind, FileErrorKind::UnknownEncoding);
    QVERIFY(usualEncodings().contains(QStringLiteral("SHIFT_JIS")));
}

void TestTextFiles::a_damaged_byte_survives_saving()
{
    const QByteArray bytes = QByteArray("é").repeated(40) + "\xFF damaged\n";
    const FileResult<TextFile> file = readTextFile(write("a.txt", bytes), {});
    QVERIFY(file.ok());
    QCOMPARE(file.value->encoding.name, QStringLiteral("UTF-8"));
    QCOMPARE(file.value->keptByteCount, 1);

    TextSaveOptions saving;
    saving.encoding = file.value->encoding;
    saving.encodingWhenRead = file.value->encoding.name;
    QVERIFY(saveTextFile(place("a.txt"), file.value->lines, saving).ok());
    QCOMPARE(bytesOf(place("a.txt")), bytes);
    // Another encoding cannot hold the byte, and says so.
    saving.encoding.name = QStringLiteral("UTF-16LE");
    QCOMPARE(saveTextFile(place("a.txt"), file.value->lines, saving).unrepresentableCount, 1);
    QCOMPARE(bytesOf(place("a.txt")), bytes);
}

void TestTextFiles::characters_across_the_reading_blocks_stay_whole()
{
    const QByteArray bytes = "x" + QByteArray("€uro 😀\r\n").repeated(200'000);
    const FileResult<TextFile> file = readTextFile(write("a.txt", bytes), {});
    QVERIFY(file.ok());
    QCOMPARE(file.value->lines.size(), size_t(200'000));
    QCOMPARE(file.value->keptByteCount, 0);
    TextSaveOptions saving;
    QVERIFY(saveTextFile(place("b.txt"), file.value->lines, saving).ok());
    QVERIFY(bytesOf(place("b.txt")) == bytes);
}

void TestTextFiles::a_binary_file_is_recognized()
{
    const QByteArray bytes("\x7F" "ELF\2\1\1\0\0\0\0\0\0\0\0\0\3\0\x3E\0\1\0\0\0\x90\xFF", 26);
    const FileResult<TextFile> file = readTextFile(write("a.out", bytes), {});
    QVERIFY(file.ok());
    QVERIFY(file.value->looksBinary);
}

void TestTextFiles::what_cannot_be_read_says_why()
{
    const FileError missing = readTextFile(place("missing.txt"), {}).error;
    QCOMPARE(missing.kind, FileErrorKind::NotFound);
    QVERIFY(!missing.reason.isEmpty());
    QCOMPARE(readTextFile(m_folder->path(), {}).error.kind, FileErrorKind::IsAFolder);
    QCOMPARE(readTextFile(QStringLiteral("/dev/zero"), {}).error.kind, FileErrorKind::NotAFile);
    // What version control programs pass for a file that is not there.
    QVERIFY(readTextFile(QStringLiteral("/dev/null"), {}).ok());
    if (::geteuid() != 0) {
        const QString path = write("secret.txt", "x");
        QVERIFY(QFile::setPermissions(path, {}));
        QCOMPARE(readTextFile(path, {}).error.kind, FileErrorKind::PermissionDenied);
    }
}

void TestTextFiles::a_cancelled_read_stops()
{
    std::stop_source stop;
    stop.request_stop();
    QCOMPARE(readTextFile(write("a.txt", "x\n"), {}, stop.get_token()).error.kind, FileErrorKind::Cancelled);
}

void TestTextFiles::long_lines_are_broken_and_joined_again()
{
    TextReadOptions reading;
    reading.charactersPerLineLimit = 4;
    const FileResult<TextFile> file = readTextFile(write("a.txt", "abcdefghij\nabcd\n"), reading);
    QVERIFY(file.ok());
    const TextLines expected{{"abcd", LineEnding::Artificial},
                             {"efgh", LineEnding::Artificial},
                             {"ij", LineEnding::LineFeed},
                             {"abcd", LineEnding::LineFeed}};
    QVERIFY(file.value->lines == expected);
    QVERIFY(saveTextFile(place("a.txt"), file.value->lines, {}).ok());
    QCOMPARE(bytesOf(place("a.txt")), QByteArray("abcdefghij\nabcd\n"));
}

void TestTextFiles::control_z_ends_the_text_and_what_follows_is_kept()
{
    TextReadOptions reading;
    reading.controlZIsEndOfFile = true;
    const FileResult<TextFile> file = readTextFile(write("a.txt", "one\r\n\x1Arest\r\n"), reading);
    QVERIFY(file.ok());
    QCOMPARE(file.value->lines.size(), size_t(1));
    TextSaveOptions saving;
    saving.textAfterEnd = file.value->textAfterEnd;
    QVERIFY(saveTextFile(place("a.txt"), file.value->lines, saving).ok());
    QCOMPARE(bytesOf(place("a.txt")), QByteArray("one\r\n\x1Arest\r\n"));
}

void TestTextFiles::the_bytes_of_a_file_are_read_in_blocks()
{
    const FileResult<BlockReader> reader = BlockReader::open(write("a.bin", "0123456789"));
    QVERIFY(reader.ok());
    QCOMPARE(reader.value->size(), 10);
    QCOMPARE(*reader.value->read(2, 4).value, QByteArray("2345"));
    QCOMPARE(*reader.value->read(8, 100).value, QByteArray("89"));
    QCOMPARE(*reader.value->read(10, 1).value, QByteArray());
}

void TestTextFiles::characters_the_encoding_cannot_hold_are_reported_first()
{
    const QString path = write("a.txt", "old");
    const TextLines lines{{"fine", LineEnding::LineFeed}, {"a 你 b", LineEnding::None}};
    TextSaveOptions saving;
    saving.encoding.name = QStringLiteral("ISO-8859-1");
    TextSaveResult saved = saveTextFile(path, lines, saving);
    QCOMPARE(saved.error.kind, FileErrorKind::UnrepresentableCharacters);
    QCOMPARE(saved.unrepresentable.size(), size_t(1));
    QCOMPARE(saved.unrepresentable.front().line, 1);
    QCOMPARE(saved.unrepresentable.front().column, 2);
    QCOMPARE(saved.unrepresentable.front().character, U'你');
    QCOMPARE(bytesOf(path), QByteArray("old"));
    QCOMPARE(names(), QStringList{"a.txt"});

    saving.replaceUnrepresentable = true;
    QVERIFY(saveTextFile(path, lines, saving).ok());
    QCOMPARE(bytesOf(path), QByteArray("fine\na ? b"));
}

void TestTextFiles::a_file_changed_by_another_program_is_not_replaced()
{
    const FileResult<TextFile> file = readTextFile(write("a.txt", "one\n"), {});
    QVERIFY(file.ok());
    QCOMPARE(compareWithDisk(place("a.txt"), file.value->stamp), DiskState::Unchanged);
    write("a.txt", "another program\n");
    QCOMPARE(compareWithDisk(place("a.txt"), file.value->stamp), DiskState::Changed);

    TextSaveOptions saving;
    saving.expected = file.value->stamp;
    QCOMPARE(saveTextFile(place("a.txt"), file.value->lines, saving).error.kind, FileErrorKind::ChangedOnDisk);
    QCOMPARE(bytesOf(place("a.txt")), QByteArray("another program\n"));

    // Two saves in a row work with the stamp the first one gave.
    saving.expected.reset();
    const TextSaveResult saved = saveTextFile(place("a.txt"), file.value->lines, saving);
    QVERIFY(saved.ok());
    saving.expected = saved.stamp;
    QVERIFY(saveTextFile(place("a.txt"), file.value->lines, saving).ok());
}

void TestTextFiles::saving_keeps_permissions_and_writes_through_a_link()
{
    const QString path = write("script.sh", "old\n");
    QCOMPARE(::chmod(qPrintable(path), 0750), 0);
    QVERIFY(QFile::link(QStringLiteral("script.sh"), place("link")));
    QVERIFY(saveTextFile(place("link"), {{"new", LineEnding::LineFeed}}, {}).ok());
    QVERIFY(QFileInfo(place("link")).isSymLink());
    QCOMPARE(bytesOf(path), QByteArray("new\n"));
    struct stat status;
    QCOMPARE(::stat(qPrintable(path), &status), 0);
    QCOMPARE(status.st_mode & 0777, mode_t(0750));
}

void TestTextFiles::a_read_only_file_is_not_replaced_by_itself()
{
    if (::geteuid() == 0)
        QSKIP("root may write everything");
    const QString path = write("a.txt", "old");
    QCOMPARE(::chmod(qPrintable(path), 0444), 0);
    TextSaveOptions saving;
    QCOMPARE(saveTextFile(path, {{"new"}}, saving).error.kind, FileErrorKind::ReadOnly);
    QCOMPARE(bytesOf(path), QByteArray("old"));
    saving.replaceReadOnly = true;
    QVERIFY(saveTextFile(path, {{"new"}}, saving).ok());
    QCOMPARE(bytesOf(path), QByteArray("new"));
}

void TestTextFiles::a_failed_write_leaves_the_old_file_whole()
{
    // A limit on the size of files stands in for a full disk: the write fails halfway.
    const QString path = write("a.txt", "old");
    rlimit previous;
    QCOMPARE(::getrlimit(RLIMIT_FSIZE, &previous), 0);
    std::signal(SIGXFSZ, SIG_IGN);
    const rlimit small{1000, previous.rlim_max};
    QCOMPARE(::setrlimit(RLIMIT_FSIZE, &small), 0);
    const TextSaveResult saved = saveTextFile(path, {{QString(5000, u'x'), LineEnding::LineFeed}}, {});
    ::setrlimit(RLIMIT_FSIZE, &previous);
    QVERIFY(!saved.ok());
    QVERIFY(!saved.error.reason.isEmpty());
    QCOMPARE(bytesOf(path), QByteArray("old"));
    QCOMPARE(names(), QStringList{"a.txt"});
}

void TestTextFiles::a_failed_backup_stops_the_save()
{
    const QString path = write("a.txt", "old");
    QVERIFY(QDir().mkdir(place("a.~txt")));
    TextSaveOptions saving;
    saving.backup.beforeSave = true;
    QCOMPARE(saveTextFile(path, {{"new"}}, saving).error.kind, FileErrorKind::BackupFailed);
    QCOMPARE(bytesOf(path), QByteArray("old"));

    QVERIFY(QDir().rmdir(place("a.~txt")));
    QVERIFY(saveTextFile(path, {{"new"}}, saving).ok());
    QCOMPARE(bytesOf(path), QByteArray("new"));
    QCOMPARE(bytesOf(place("a.~txt")), QByteArray("old"));
}

void TestTextFiles::conversions_before_saving()
{
    TextSaveOptions saving;
    saving.trimTrailingWhitespace = true;
    saving.leadingSpacesToTabStop = 4;
    const TextSaveResult saved =
        saveTextFile(place("a.txt"), {{"      code  ", LineEnding::CarriageReturnLineFeed}}, saving);
    QVERIFY(saved.ok());
    QVERIFY(!saved.linesUnchanged);
    QCOMPARE(bytesOf(place("a.txt")), QByteArray("\t  code\r\n"));
}

QTEST_GUILESS_MAIN(TestTextFiles)
#include "test_text_files.moc"
