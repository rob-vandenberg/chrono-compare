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

#include "mediacompare/media_comparison.h"
#include "mediacompare/media_names.h"

#include <QFile>
#include <QLocale>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>

// --- Version ------------------------------------------------------------
// test_media_core.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

using namespace chrono_compare;

namespace {

QByteArray number(quint64 value, int bytes)
{
    QByteArray result;
    for (int i = bytes - 1; i >= 0; --i) {
        result.append(char(value >> (8 * i)));
    }
    return result;
}

QByteArray little(quint32 value)
{
    QByteArray bytes = number(value, 4);
    std::ranges::reverse(bytes);
    return bytes;
}

QByteArray synchsafe(quint32 value)
{
    QByteArray result;
    for (int i = 3; i >= 0; --i) {
        result.append(char((value >> (7 * i)) & 0x7f));
    }
    return result;
}

QByteArray utf16(const QString& text, bool bigEndian)
{
    QByteArray bytes = bigEndian ? QByteArray("\xfe\xff") : QByteArray("\xff\xfe");
    for (const QChar c : text) {
        bytes.append(char(bigEndian ? c.unicode() >> 8 : c.unicode()));
        bytes.append(char(bigEndian ? c.unicode() : c.unicode() >> 8));
    }
    return bytes;
}

QByteArray frame(int version, const char* name, const QByteArray& content, int flags = 0)
{
    const auto size = quint32(content.size());
    if (version == 2) {
        return name + number(size, 3) + content;
    }
    return name + (version == 4 ? synchsafe(size) : number(size, 4)) + number(quint64(flags), 2) + content;
}

QByteArray id3(int version, const QByteArray& frames, int flags = 0)
{
    return "ID3" + QByteArray(1, char(version)) + QByteArray(1, '\0') + QByteArray(1, char(flags))
        + synchsafe(quint32(frames.size())) + frames;
}

QByteArray latin(const QByteArray& text)
{
    return QByteArray(1, '\0') + text;
}

// Frames of 128 kbit/s at 44100 Hz, 417 bytes each, with nothing in them.
QByteArray sound(int frames = 100)
{
    const QByteArray one = QByteArray("\xff\xfb\x90\x00", 4) + QByteArray(413, '\0');
    return one.repeated(frames);
}

QByteArray box(const QByteArray& name, const QByteArray& content)
{
    return number(quint64(content.size()) + 8, 4) + name + content;
}

QByteArray item(const QByteArray& name, int type, const QByteArray& value)
{
    return box(name, box("data", number(quint64(type), 4) + number(0, 4) + value));
}

QByteArray flacBlock(int type, bool isLast, const QByteArray& content)
{
    return QByteArray(1, char(type | (isLast ? 0x80 : 0))) + number(quint64(content.size()), 3) + content;
}

// 10 seconds at 44100 Hz, stereo, 16 bits.
QByteArray streamInfo()
{
    const quint64 packed = (quint64(44100) << 44) | (quint64(1) << 41) | (quint64(15) << 36) | 441000;
    return QByteArray(10, '\0') + number(packed, 8) + QByteArray(16, '\x5a');
}

QByteArray comments(const QList<QByteArray>& texts)
{
    QByteArray bytes = little(4) + "test" + little(quint32(texts.size()));
    for (const QByteArray& text : texts) {
        bytes += little(quint32(text.size())) + text;
    }
    return bytes;
}

QString valueOf(const MediaFile& file, const char* key)
{
    for (const auto* fields : {&file.metadata, &file.audio}) {
        for (const MediaField& field : *fields) {
            if (field.key == QLatin1String(key)) {
                return field.value;
            }
        }
    }
    return QStringLiteral("(not there)");
}

} // namespace

class TestMediaCore : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates)); }
    void an_mp3_file_tells_its_tags_and_its_sound();
    void every_encoding_of_id3_is_read_data();
    void every_encoding_of_id3_is_read();
    void the_old_forms_of_id3_are_read();
    void an_unsynchronised_tag_and_an_extended_header_are_read();
    void a_variable_bit_rate_gives_the_right_length();
    void a_flac_file_tells_its_tags_and_its_sound();
    void an_mp4_file_tells_its_tags_and_its_sound();
    void a_cut_off_file_gives_the_tags_that_are_there_data();
    void a_cut_off_file_gives_the_tags_that_are_there();
    void sizes_that_lie_take_no_room_data();
    void sizes_that_lie_take_no_room();
    void a_missing_file_and_one_that_is_no_media_are_told();
    void the_fields_are_compared_by_name_and_value();
    void an_unimportant_field_makes_no_important_difference();
    void files_with_the_same_tags_and_another_sound_differ();

private:
    QString write(const QString& name, const QByteArray& bytes);
    MediaFile load(const QByteArray& bytes) { return loadMediaFile(write(QStringLiteral("file"), bytes)); }

    QTemporaryDir m_folder;
};

QString TestMediaCore::write(const QString& name, const QByteArray& bytes)
{
    QFile file(m_folder.filePath(name));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? file.fileName() : QString();
}

void TestMediaCore::an_mp3_file_tells_its_tags_and_its_sound()
{
    const QByteArray picture = QByteArray("\0image/png\0\3cover\0", 18) + "PICTURE";
    const QByteArray frames = frame(3, "TIT2", latin("The Title")) + frame(3, "TPE1", latin("Someone"))
        + frame(3, "TCON", latin("(17)")) + frame(3, "TRCK", latin("3/12"))
        + frame(3, "COMM", latin("eng") + QByteArray(1, '\0') + "A comment")
        + frame(3, "TXXX", latin("Catalog") + QByteArray(1, '\0') + "42") + frame(3, "APIC", picture)
        + frame(3, "PRIV", QByteArray("WM/Example\0", 11) + "\x01\xff") + QByteArray(64, '\0');
    const MediaFile file = load(id3(3, frames) + sound());
    QVERIFY(file.error.ok());
    QCOMPARE(file.remarks, QStringList());
    QCOMPARE(file.formatText, QStringLiteral("ID3v2.3"));
    QCOMPARE(valueOf(file, "title"), QStringLiteral("The Title"));
    QCOMPARE(valueOf(file, "genre"), QStringLiteral("Rock"));
    QCOMPARE(valueOf(file, "track-number"), QStringLiteral("3/12"));
    QCOMPARE(valueOf(file, "comment"), QStringLiteral("A comment"));
    QCOMPARE(valueOf(file, "text:catalog"), QStringLiteral("42"));
    QCOMPARE(valueOf(file, "private:WM/Example"), QStringLiteral("01 FF"));
    QCOMPARE(valueOf(file, "picture:3"), QStringLiteral("image/png, cover, 7 bytes"));
    QCOMPARE(mediaCaption(QStringLiteral("picture:3")), QStringLiteral("Picture (Front cover)"));
    QCOMPARE(valueOf(file, "audio-data"), QStringLiteral("41,700 bytes"));
    QCOMPARE(valueOf(file, "audio-length"), QStringLiteral("0:00:02.606"));
    QCOMPARE(valueOf(file, "audio-bit-rate"), QStringLiteral("128 kbit/s"));
    QCOMPARE(valueOf(file, "audio-sample-rate"), QStringLiteral("44,100 Hz"));
    QCOMPARE(valueOf(file, "audio-channels"), QStringLiteral("Stereo"));
    QCOMPARE(file.metadata.first().key, QStringLiteral("title"));
}

void TestMediaCore::every_encoding_of_id3_is_read_data()
{
    const QString text = QString::fromUtf8("Café");
    QTest::addColumn<QByteArray>("content");
    QTest::newRow("Latin 1") << QByteArray("\0Caf\xe9", 5);
    QTest::newRow("UTF-16 little endian") << QByteArray("\1", 1) + utf16(text, false) + QByteArray(2, '\0');
    QTest::newRow("UTF-16 big endian") << QByteArray("\1", 1) + utf16(text, true);
    QTest::newRow("UTF-16 without a mark") << QByteArray("\2", 1) + utf16(text, true).sliced(2);
    QTest::newRow("UTF-8") << QByteArray("\3", 1) + text.toUtf8() + QByteArray(1, '\0');
}

void TestMediaCore::every_encoding_of_id3_is_read()
{
    QFETCH(QByteArray, content);
    const MediaFile file = load(id3(4, frame(4, "TALB", content)) + sound(3));
    QCOMPARE(valueOf(file, "album"), QString::fromUtf8("Café"));
}

void TestMediaCore::the_old_forms_of_id3_are_read()
{
    const MediaFile file = load(id3(2, frame(2, "TT2", latin("Old")) + frame(2, "COM", latin("eng") + QByteArray(1, '\0') + "Words"))
                                + sound(3));
    QCOMPARE(file.formatText, QStringLiteral("ID3v2.2"));
    QCOMPARE(valueOf(file, "title"), QStringLiteral("Old"));
    QCOMPARE(valueOf(file, "comment"), QStringLiteral("Words"));

    const auto padded = [](const QByteArray& text, int size) { return text + QByteArray(size - text.size(), '\0'); };
    const QByteArray oldest = "TAG" + padded("Song", 30) + padded("Band", 30) + padded("Album", 30) + "1999"
        + padded("Nice", 28) + QByteArray("\0\7\x11", 3);
    const MediaFile end = load(id3(3, frame(3, "TIT2", latin("Newer song"))) + sound(3) + oldest);
    QCOMPARE(end.formatText, QStringLiteral("ID3v2.3, ID3v1.1"));
    QCOMPARE(valueOf(end, "title"), QStringLiteral("Newer song"));
    QCOMPARE(valueOf(end, "artist"), QStringLiteral("Band"));
    QCOMPARE(valueOf(end, "track-number"), QStringLiteral("7"));
    QCOMPARE(valueOf(end, "genre"), QStringLiteral("Rock"));
    QCOMPARE(end.soundLength(), 3 * 417);
}

void TestMediaCore::an_unsynchronised_tag_and_an_extended_header_are_read()
{
    const QByteArray plain = QByteArray("o\0", 2) + QByteArray("\xff\xe0", 2);
    QByteArray changed = frame(3, "PRIV", plain);
    changed.replace(QByteArray("\xff\xe0", 2), QByteArray("\xff\0\xe0", 3));
    const QByteArray extended = number(6, 4) + QByteArray(6, '\0');
    const MediaFile old = load(id3(3, extended + changed + frame(3, "TIT2", latin("After")), 0xc0) + sound(3));
    QCOMPARE(valueOf(old, "private:o"), QStringLiteral("FF E0"));
    QCOMPARE(valueOf(old, "title"), QStringLiteral("After"));

    // Version 2.4 does it frame by frame, and its size counts the changed bytes.
    QByteArray content = plain;
    content.replace(QByteArray("\xff\xe0", 2), QByteArray("\xff\0\xe0", 3));
    const QByteArray newer = synchsafe(6) + QByteArray("\1\0", 2);
    const MediaFile file =
        load(id3(4, newer + frame(4, "PRIV", content, 0x02) + frame(4, "TIT2", latin("After")), 0x40) + sound(3));
    QCOMPARE(valueOf(file, "private:o"), QStringLiteral("FF E0"));
    QCOMPARE(valueOf(file, "title"), QStringLiteral("After"));

    const QByteArray packed = qCompress(latin("Packed")); // the length stands in front, as ID3v2.3 wants it
    const MediaFile unpacked = load(id3(3, frame(3, "TIT2", packed, 0x80)) + sound(3));
    QCOMPARE(valueOf(unpacked, "title"), QStringLiteral("Packed"));
}

void TestMediaCore::a_variable_bit_rate_gives_the_right_length()
{
    QByteArray bytes = sound(50);
    bytes.replace(4 + 32, 12, "Xing" + number(1, 4) + number(1000, 4));
    const MediaFile file = load(bytes);
    QCOMPARE(valueOf(file, "audio-length"), QStringLiteral("0:00:26.122"));
    QCOMPARE(valueOf(file, "audio-bit-rate"), QStringLiteral("6 kbit/s on average"));
    bytes = sound(50);
    bytes.replace(4 + 32, 18, "VBRI" + QByteArray(10, '\0') + number(1000, 4));
    QCOMPARE(valueOf(load(bytes), "audio-length"), QStringLiteral("0:00:26.122"));
}

void TestMediaCore::a_flac_file_tells_its_tags_and_its_sound()
{
    const QByteArray picture = number(3, 4) + number(10, 4) + "image/jpeg" + number(0, 4) + QByteArray(16, '\0')
        + number(5, 4) + "BYTES";
    const MediaFile file = load("fLaC" + flacBlock(0, false, streamInfo())
                                + flacBlock(4, false, comments({"Title=A song", "ARTIST=One", "ARTIST=Two", "MyTag=x"}))
                                + flacBlock(1, false, QByteArray(40, '\0')) + flacBlock(6, true, picture)
                                + QByteArray(80000, 's'));
    QCOMPARE(file.remarks, QStringList());
    QCOMPARE(file.formatText, QStringLiteral("FLAC"));
    QCOMPARE(valueOf(file, "title"), QStringLiteral("A song"));
    QCOMPARE(valueOf(file, "artist"), QStringLiteral("One"));
    QCOMPARE(valueOf(file, "text:mytag"), QStringLiteral("x"));
    QCOMPARE(valueOf(file, "picture:3"), QStringLiteral("image/jpeg, 5 bytes"));
    QCOMPARE(valueOf(file, "audio-length"), QStringLiteral("0:00:10.000"));
    QCOMPARE(valueOf(file, "audio-bit-rate"), QStringLiteral("64 kbit/s on average"));
    QCOMPARE(valueOf(file, "audio-bits"), QStringLiteral("16"));
    QCOMPARE(file.soundLength(), 80000);
}

void TestMediaCore::an_mp4_file_tells_its_tags_and_its_sound()
{
    const QByteArray items = item("\xa9nam", 1, "A song") + item("\xa9" "ART", 1, "Someone")
        + item("trkn", 0, QByteArray("\0\0\0\2\0\x9\0\0", 8)) + item("tmpo", 21, number(120, 2))
        + item("covr", 14, "\x89PNG data")
        + box("----", box("mean", number(0, 4) + "com.example") + box("name", number(0, 4) + "Catalog")
                          + box("data", number(1, 4) + number(0, 4) + "42"));
    const QByteArray meta = box("meta", number(0, 4) + box("hdlr", QByteArray(24, '\0')) + box("ilst", items));
    const QByteArray entry = box("mp4a", QByteArray(16, '\0') + number(2, 2) + number(16, 2) + number(0, 4)
                                             + number(quint64(48000) << 16, 4));
    const QByteArray media = box("mdhd", QByteArray(12, '\0') + number(48000, 4) + number(480000, 4) + number(0, 4))
        + box("hdlr", QByteArray(8, '\0') + "soun" + QByteArray(12, '\0'))
        + box("minf", box("stbl", box("stsd", number(0, 4) + number(1, 4) + entry)));
    const QByteArray moov = box("moov", box("mvhd", QByteArray(12, '\0') + number(1000, 4) + number(9000, 4))
                                            + box("trak", box("mdia", media)) + box("udta", meta));
    const MediaFile file = load(box("ftyp", "M4A " + number(0, 4)) + moov + box("mdat", QByteArray(160000, 's')));
    QCOMPARE(file.remarks, QStringList());
    QCOMPARE(file.formatText, QStringLiteral("MP4 (M4A)"));
    QCOMPARE(valueOf(file, "title"), QStringLiteral("A song"));
    QCOMPARE(valueOf(file, "artist"), QStringLiteral("Someone"));
    QCOMPARE(valueOf(file, "track-number"), QStringLiteral("2/9"));
    QCOMPARE(valueOf(file, "beats-per-minute"), QStringLiteral("120"));
    QCOMPARE(valueOf(file, "text:catalog"), QStringLiteral("42"));
    QCOMPARE(valueOf(file, "picture:3"), QStringLiteral("image/png, 9 bytes"));
    QCOMPARE(valueOf(file, "audio-length"), QStringLiteral("0:00:10.000"));
    QCOMPARE(valueOf(file, "audio-bit-rate"), QStringLiteral("128 kbit/s on average"));
    QCOMPARE(valueOf(file, "audio-sample-rate"), QStringLiteral("48,000 Hz"));
    QCOMPARE(valueOf(file, "audio-data"), QStringLiteral("160,000 bytes"));
}

void TestMediaCore::a_cut_off_file_gives_the_tags_that_are_there_data()
{
    QTest::addColumn<QByteArray>("bytes");
    const QByteArray tag = id3(3, frame(3, "TIT2", latin("Kept")) + frame(3, "TALB", latin("Lost, it is too long")));
    QTest::newRow("MP3") << tag.chopped(10);
    const QByteArray block = flacBlock(4, true, comments({"TITLE=Kept", "ALBUM=Lost, it is too long"}));
    QTest::newRow("FLAC with a wrong length") << "fLaC" + flacBlock(0, false, streamInfo())
            + QByteArray(block).replace(1, 3, number(quint64(block.size()) - 14, 3)).chopped(10);
    const QByteArray items = item("\xa9nam", 1, "Kept") + item("\xa9" "alb", 1, "Lost, it is too long");
    const QByteArray moov =
        box("moov", box("udta", box("meta", number(0, 4) + box("ilst", items + "\x7f\xff\xff\xff" "free"))));
    QTest::newRow("MP4") << box("ftyp", "M4A ") + moov;
}

void TestMediaCore::a_cut_off_file_gives_the_tags_that_are_there()
{
    QFETCH(QByteArray, bytes);
    const MediaFile file = load(bytes);
    QVERIFY(file.error.ok());
    QCOMPARE(valueOf(file, "title"), QStringLiteral("Kept"));
    QVERIFY(!file.remarks.isEmpty());
}

void TestMediaCore::sizes_that_lie_take_no_room_data()
{
    QTest::addColumn<QByteArray>("bytes");
    const QByteArray huge("\xff\xff\xff\xff", 4);
    QTest::newRow("ID3 frame") << id3(3, "TIT2" + huge + number(0, 2) + latin("x")) + sound(3);
    QTest::newRow("ID3 tag") << QByteArray("ID3\3\0\0\x7f\x7f\x7f\x7f", 10) + frame(3, "TIT2", latin("x"));
    QTest::newRow("FLAC comments") << "fLaC" + flacBlock(4, true, little(0) + huge + huge);
    QTest::newRow("FLAC picture") << "fLaC" + flacBlock(6, true, number(3, 4) + huge + huge);
    QTest::newRow("FLAC block") << QByteArray("fLaC\4\xff\xff\xff", 8);
    QTest::newRow("MP4 box") << box("ftyp", "M4A ") + huge + "moov" + huge + "udta";
    QTest::newRow("MP4 long box") << box("ftyp", "M4A ") + number(1, 4) + "moov" + huge + huge;
    QTest::newRow("MP4 small box") << box("ftyp", "M4A ") + number(3, 4) + "moov" + huge + huge;
}

void TestMediaCore::sizes_that_lie_take_no_room()
{
    QFETCH(QByteArray, bytes);
    const MediaFile file = load(bytes);
    QVERIFY(file.error.ok());
    QVERIFY(!file.remarks.isEmpty());
}

void TestMediaCore::a_missing_file_and_one_that_is_no_media_are_told()
{
    QCOMPARE(loadMediaFile(m_folder.filePath(QStringLiteral("nowhere.mp3"))).error.kind, FileErrorKind::NotFound);
    QCOMPARE(load("Just a text.").remarks, QStringList{QStringLiteral("This is not a FLAC, MP3 or MP4 file.")});
    QVERIFY(load({}).error.ok());
    std::stop_source stop;
    stop.request_stop();
    const QString path = write(QStringLiteral("file"), id3(3, frame(3, "TIT2", latin("x"))) + sound(3));
    QCOMPARE(loadMediaFile(path, stop.get_token()).error.kind, FileErrorKind::Cancelled);
}

void TestMediaCore::the_fields_are_compared_by_name_and_value()
{
    const MediaFile left = load(id3(3, frame(3, "TIT2", latin("Song")) + frame(3, "TPE1", latin("One"))
                                           + frame(3, "PRIV", QByteArray("a\0", 2) + "\x01"))
                                + sound(3));
    const MediaFile right = load("fLaC"
                                 + flacBlock(4, true, comments({"ARTIST=Zero", "ARTIST=One", "ALBUM=Only here", "TITLE=song"}))
                                 + QByteArray(100, 's'));
    const MediaComparison comparison = compareMedia(left, right, {});
    QStringList rows;
    for (const MediaRow& row : comparison.rows) {
        if (row.group == MediaGroup::Metadata) {
            rows.append(QStringLiteral("%1: %2 | %3 %4")
                            .arg(row.field().caption, row.left ? row.left->value : QStringLiteral("-"),
                                 row.right ? row.right->value : QStringLiteral("-"))
                            .arg(int(row.kind)));
        }
    }
    QCOMPARE(rows, (QStringList{QStringLiteral("Title: Song | song 2"), QStringLiteral("Artist: - | Zero 2"),
                                QStringLiteral("Artist: One | One 0"), QStringLiteral("Album: - | Only here 2"),
                                QStringLiteral("Private (a): 01 | - 2")}));
    QCOMPARE(comparison.kind(), DifferenceKind::Important);
    QCOMPARE(mediaValueDifferences(QStringLiteral("Song"), QStringLiteral("song")).size(), 1);
}

void TestMediaCore::an_unimportant_field_makes_no_important_difference()
{
    const MediaFile left = load(id3(3, frame(3, "COMM", latin("engd") + QByteArray(1, '\0') + "One")) + sound(3));
    const MediaFile right = load(id3(3, frame(3, "COMM", latin("engd") + QByteArray(1, '\0') + "Two")) + sound(3));
    MediaSettings settings;
    settings.setImportant(QStringLiteral("comment"), false);
    QCOMPARE(compareMedia(left, right, settings).kind(), DifferenceKind::Unimportant);
    settings = MediaSettings::fromJson(settings.toJson());
    settings.setImportant(QStringLiteral("comment:d"), true);
    QCOMPARE(compareMedia(left, right, settings).kind(), DifferenceKind::Important);
}

void TestMediaCore::files_with_the_same_tags_and_another_sound_differ()
{
    const QByteArray tag = id3(3, frame(3, "TIT2", latin("Song")));
    QByteArray other = sound(20);
    other[5000] = 'x';
    const MediaFile left = loadMediaFile(write(QStringLiteral("left"), tag + sound(20)));
    const MediaFile right = loadMediaFile(write(QStringLiteral("right"), tag + other));
    QVERIFY(needsSoundComparison(left, right));
    QCOMPARE(compareMedia(left, right, {}).kind(), DifferenceKind::Same);
    QCOMPARE(compareSound(left, left, {}), SoundVerdict::Same);
    const SoundVerdict verdict = compareSound(left, right, {});
    QCOMPARE(verdict, SoundVerdict::Different);
    QCOMPARE(compareMedia(left, right, {}, verdict).kind(), DifferenceKind::Important);
    QFile::remove(right.path);
    QCOMPARE(compareSound(left, right, {}), SoundVerdict::Unknown);
}

QTEST_GUILESS_MAIN(TestMediaCore)
#include "test_media_core.moc"
