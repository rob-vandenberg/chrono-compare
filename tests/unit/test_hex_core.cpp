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

#include "hex/hex_cells.h"
#include "hex/hex_comparison.h"
#include "hex/hex_document.h"
#include "hex/hex_file.h"
#include "hex/hex_search.h"
#include "hex/hex_settings.h"
#include "hex/hex_values.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_hex_core.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

using namespace chrono_compare;

namespace {

HexContent contentOf(const QByteArray& bytes)
{
    return HexContent(piecesOf(bytes));
}

QByteArray bytesOf(const HexContent& content)
{
    QByteArray bytes(content.size(), Qt::Uninitialized);
    return content.read(0, bytes.data(), bytes.size()) ? bytes : QByteArray("unreadable");
}

HexAlignment aligned(const HexContent& left, const HexContent& right)
{
    return HexAlignment(
        compareHexContents(left, right, {0, left.size(), 0, right.size()}, ByteAlignment::Complete, {}).ranges);
}

void writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(bytes);
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("missing");
}

} // namespace

class TestHexCore : public QObject
{
    Q_OBJECT

private slots:
    void edits_are_undone_and_done_again();
    void both_digits_of_a_byte_are_undone_as_one();
    void an_insertion_moves_the_cells_behind_it();
    void the_differences_are_shown_with_16_bytes_around_them();
    void text_and_bytes_are_found_in_both_directions();
    void a_large_file_is_edited_and_saved_without_being_read_whole();
    void a_file_another_program_changed_is_not_replaced();
    void a_folder_that_cannot_be_written_leaves_the_old_file();
    void a_missing_file_says_so();
    void the_values_are_those_of_the_reference();
    void the_settings_come_back_from_json();
};

void TestHexCore::edits_are_undone_and_done_again()
{
    HexDocument document;
    document.reset(contentOf("0123456789"));
    document.apply({{2, 3, piecesOf("ab")}, {8, 0, piecesOf("XYZ")}});
    QCOMPARE(bytesOf(document.content()), QByteArray("01ab567XYZ89"));
    QVERIFY(document.isModified());
    document.undo();
    QCOMPARE(bytesOf(document.content()), QByteArray("0123456789"));
    QVERIFY(!document.isModified());
    document.redo();
    QCOMPARE(bytesOf(document.content()), QByteArray("01ab567XYZ89"));
}

void TestHexCore::both_digits_of_a_byte_are_undone_as_one()
{
    HexDocument document;
    document.reset(contentOf("ab"));
    document.apply({{1, 0, piecesOf(QByteArray("\x60"))}});
    document.amend({{1, 1, piecesOf(QByteArray("\x61"))}});
    QCOMPARE(bytesOf(document.content()), QByteArray("aab"));
    document.undo();
    QCOMPARE(bytesOf(document.content()), QByteArray("ab"));
}

void TestHexCore::an_insertion_moves_the_cells_behind_it()
{
    const HexContent left = contentOf("alpha.beta left");
    HexAlignment alignment = aligned(left, left);
    QVERIFY(!alignment.hasDifferences());
    const HexSpans spans{{6, 0, piecesOf("XY")}};
    alignment.applyEdit(HexSide::Right, spans);
    QCOMPARE(alignment.cellCount(), 17);
    QCOMPARE(alignment.cellOf(HexSide::Left, 6), 8);
    QCOMPARE(alignment.cellOf(HexSide::Right, 8), 8);
    QCOMPARE(alignment.statistics().rightOnly, 2);
    // The same as comparing anew.
    QCOMPARE(alignment.ranges(), aligned(left, left.replaced(spans)).ranges());
    // And back.
    alignment.applyEdit(HexSide::Right, {{6, 2, {}}});
    QVERIFY(!alignment.hasDifferences());
    QCOMPARE(alignment.cellCount(), 15);
}

void TestHexCore::the_differences_are_shown_with_16_bytes_around_them()
{
    QByteArray bytes(1000, 'a');
    const HexContent left = contentOf(bytes);
    bytes[4] = 'b';
    bytes[500] = 'b';
    const HexAlignment alignment = aligned(left, contentOf(bytes));
    const HexVisibleCells visible(alignment, HexFilter::Differences);
    QCOMPARE(visible.count(), 4 + 1 + 16 + 33);
    QCOMPARE(visible.toCell(21), 484);
    QVERIFY(visible.isBreak(21));
    QCOMPARE(visible.fromCell(300), 21);
    QCOMPARE(HexVisibleCells(alignment, HexFilter::Same).count(), 998);
    QCOMPARE(alignment.nextRun(4).start, 500);
    QCOMPARE(alignment.previousRun(600).start, 500);
    QVERIFY(alignment.nextRun(500).isEmpty());
}

void TestHexCore::text_and_bytes_are_found_in_both_directions()
{
    const HexContent content = contentOf("one Two three two");
    const HexPattern two{*searchBytes(QStringLiteral("two"), HexSearchKind::Text), true};
    QCOMPARE(findHex(content, two, 0, true).matches, std::vector<qint64>{4});
    QCOMPARE(findHex(content, two, 5, true).matches, std::vector<qint64>{14});
    QCOMPARE(findHex(content, two, 14, false).matches, std::vector<qint64>{4});
    QCOMPARE(findAllHex(content, two, 100).matches, (std::vector<qint64>{4, 14}));
    const HexPattern bytes{*searchBytes(QStringLiteral("74 68"), HexSearchKind::Bytes)};
    QCOMPARE(findHex(content, bytes, 0, true).matches, std::vector<qint64>{8});
    QVERIFY(!searchBytes(QStringLiteral("7G"), HexSearchKind::Bytes));
}

void TestHexCore::a_large_file_is_edited_and_saved_without_being_read_whole()
{
    QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("large.bin"));
    QByteArray bytes(3 * 1024 * 1024, 'x');
    bytes[2000000] = 'M';
    writeFile(path, bytes);
    const HexFile file = loadHexFile({.path = path, .formats = defaultFileFormats(), .memoryLimit = 1024});
    QVERIFY(file.error.ok());
    char byte = 0;
    QVERIFY(!file.content.tryRead(2000000, &byte, 1));
    file.content.fetch(2000000, 1);
    QVERIFY(file.content.tryRead(2000000, &byte, 1));
    QCOMPARE(byte, 'M');

    const HexContent edited = file.content.replaced({{0, 1, piecesOf("new")}, {2000000, 1, {}}});
    const HexSaved saved = saveHexFile({.path = path,
                                        .content = edited,
                                        .format = file.format,
                                        .expected = file.stamp,
                                        .memoryLimit = 1024});
    QVERIFY2(saved.error.ok(), qPrintable(saved.error.reason));
    const QByteArray expected = "new" + bytes.sliced(1, 1999999) + bytes.sliced(2000001);
    QCOMPARE(readFile(path), expected);
    // The bytes from before can still be read, for undo.
    QCOMPARE(bytesOf(file.content), bytes);
    QVERIFY(saved.content && bytesOf(*saved.content) == expected);
}

void TestHexCore::a_file_another_program_changed_is_not_replaced()
{
    QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("file.bin"));
    writeFile(path, "before");
    const HexFile file = loadHexFile({.path = path, .formats = defaultFileFormats(), .memoryLimit = 1024});
    writeFile(path, "changed by another program");
    HexSaveRequest request{.path = path, .content = contentOf("mine"), .expected = file.stamp};
    QCOMPARE(saveHexFile(request).error.kind, FileErrorKind::ChangedOnDisk);
    QCOMPARE(readFile(path), QByteArray("changed by another program"));
    // The person says yes, and wants a backup.
    request.expected.reset();
    request.backup.beforeSave = true;
    request.backup.naming = BackupNaming::AppendBak;
    QVERIFY(saveHexFile(request).error.ok());
    QCOMPARE(readFile(path), QByteArray("mine"));
    QCOMPARE(readFile(path + QStringLiteral(".bak")), QByteArray("changed by another program"));
}

void TestHexCore::a_folder_that_cannot_be_written_leaves_the_old_file()
{
    QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("file.bin"));
    writeFile(path, "before");
    QFile::setPermissions(folder.path(), QFile::ReadOwner | QFile::ExeOwner);
    const FileError error = saveHexFile({.path = path, .content = contentOf("after")}).error;
    QFile::setPermissions(folder.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QVERIFY(!error.ok());
    QCOMPARE(readFile(path), QByteArray("before"));
}

void TestHexCore::a_missing_file_says_so()
{
    const HexFile file = loadHexFile({.path = QStringLiteral("/nowhere/at/all"), .formats = defaultFileFormats()});
    QCOMPARE(file.error.kind, FileErrorKind::NotFound);
}

void TestHexCore::the_values_are_those_of_the_reference()
{
    QLocale::setDefault(QLocale::c());
    const QByteArray bytes("alpha.be");
    QCOMPARE(hexValueText(HexValue::Byte, bytes, true), QStringLiteral("97"));
    QCOMPARE(hexValueText(HexValue::TwoBytes, bytes, true), QStringLiteral("27745"));
    QCOMPARE(hexValueText(HexValue::FourBytes, bytes, true), QStringLiteral("1752198241"));
    QCOMPARE(hexValueText(HexValue::FloatingSingle, bytes, true), QStringLiteral("4.54146877534119E24"));
    QCOMPARE(hexValueText(HexValue::TwoBytes, bytes, false), QStringLiteral("24940"));
    QCOMPARE(hexValueText(HexValue::FloatingDouble, bytes.first(5), true), QString());
}

void TestHexCore::the_settings_come_back_from_json()
{
    HexSettings settings;
    settings.alignment = ByteAlignment::Fast;
    settings.rightEditingDisabled = true;
    settings.description = QStringLiteral("firmware");
    settings.sameFormat = false;
    settings.rightFormat = QStringLiteral("builtin.executable");
    settings.memoryLimit = 8;
    QCOMPARE(HexSettings::fromJson(settings.toJson()), settings);
    QCOMPARE(HexSettings::fromJson({}), HexSettings());
}

QTEST_GUILESS_MAIN(TestHexCore)
#include "test_hex_core.moc"
