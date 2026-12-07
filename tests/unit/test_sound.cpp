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

#include "mediaplay/sound_child.h"
#include "mediaplay/sound_player.h"
#include "sound_samples.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <cmath>

// --- Version ------------------------------------------------------------
// test_sound.cpp 0.2.30

// --- Version history ----------------------------------------------------
// v0.2.30: Initial release

using namespace chrono_compare;

namespace {

constexpr qint64 second = soundRate;

std::vector<float> soundOf(SoundDecoder& decoder)
{
    std::vector<float> sound;
    std::vector<float> piece(4096 * soundChannels);
    for (qint64 got = decoder.read(piece.data(), 4096); got > 0; got = decoder.read(piece.data(), 4096)) {
        sound.insert(sound.end(), piece.begin(), piece.begin() + got * qint64(soundChannels));
    }
    return sound;
}

// The frame where the tone begins.
qint64 startOfTone(const std::vector<float>& sound)
{
    const auto loud = std::ranges::find_if(sound, [](float sample) { return std::abs(sample) > 0.2F; });
    return (loud - sound.begin()) / qint64(soundChannels);
}

bool isNear(qint64 frame, qint64 wanted)
{
    const bool isSo = std::abs(frame - wanted) < second / 50;
    if (!isSo) {
        qWarning() << frame << "is not near" << wanted;
    }
    return isSo;
}

} // namespace

class TestSound : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { setSoundDevice(SoundDevice::Silent); }
    void every_kind_is_decoded_data();
    void every_kind_is_decoded();
    void a_file_that_cannot_be_played_says_why_data();
    void a_file_that_cannot_be_played_says_why();
    void a_damaged_file_fails_alone_data() { every_kind_is_decoded_data(); }
    void a_damaged_file_fails_alone();
    void a_file_is_played_to_its_end();
    void a_slider_dragged_to_the_end_ends_the_sound();
    void a_file_that_is_cut_off_is_told();
    void the_other_side_goes_on_at_the_same_place();
    void a_file_deleted_while_it_plays_is_told_when_it_is_needed_again();

private:
    QString write(const QByteArray& bytes) const;

    QTemporaryDir m_folder;
};

QString TestSound::write(const QByteArray& bytes) const
{
    QFile file(m_folder.filePath(QStringLiteral("a file é")));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? file.fileName() : QString();
}

void TestSound::every_kind_is_decoded_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("MP3") << sound_samples::mp3;
    QTest::newRow("MP3 with a tag") << QByteArray("ID3\3\0\0\0\0\1\0", 10) + QByteArray(128, '\0') + sound_samples::mp3;
    QTest::newRow("FLAC") << sound_samples::flac;
    QTest::newRow("AAC in MP4") << sound_samples::m4a;
    QTest::newRow("AAC alone") << sound_samples::adts;
}

void TestSound::every_kind_is_decoded()
{
    QFETCH(const QByteArray, bytes);
    const OpenedSound opened = openSound(write(bytes));
    QVERIFY(opened.decoder != nullptr);
    QVERIFY(opened.decoder->length().has_value());
    // A coder may add some silence.
    const qint64 length = *opened.decoder->length();
    QVERIFY2(length >= second * 3 / 2 - 100 && length < second * 8 / 5, qPrintable(QString::number(length)));
    const std::vector<float> sound = soundOf(*opened.decoder);
    QVERIFY(isNear(qint64(sound.size() / soundChannels), length));
    const qint64 tone = startOfTone(sound);
    QVERIFY2(tone >= second / 2 - 100 && tone < second * 3 / 5, qPrintable(QString::number(tone)));
    QCOMPARE(sound.at(size_t(tone + 300) * 2), sound.at(size_t(tone + 300) * 2 + 1)); // both channels
    QVERIFY(opened.decoder->seek(tone - second / 4));
    QVERIFY(isNear(startOfTone(soundOf(*opened.decoder)), second / 4));
    QCOMPARE(opened.decoder->problem(), SoundProblem::None);
}

void TestSound::a_file_that_cannot_be_played_says_why_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<SoundProblem>("problem");
    QTest::newRow("empty") << QByteArray() << SoundProblem::UnknownKind;
    QTest::newRow("text") << QByteArray("This is only text. ").repeated(50) << SoundProblem::UnknownKind;
    QTest::newRow("FLAC, only its start") << sound_samples::flac.first(30) << SoundProblem::Damaged;
    QTest::newRow("MP4, only its start") << sound_samples::m4a.first(200) << SoundProblem::Damaged;
    QByteArray other = sound_samples::m4a;
    QTest::newRow("MP4, of another kind") << other.replace("mp4a", "alac") << SoundProblem::UnknownKind;
    QByteArray locked = sound_samples::m4a;
    QTest::newRow("MP4, bought with a lock") << locked.replace("mp4a", "drms") << SoundProblem::Encrypted;
}

void TestSound::a_file_that_cannot_be_played_says_why()
{
    QFETCH(const QByteArray, bytes);
    QFETCH(const SoundProblem, problem);
    QCOMPARE(openSound(write(bytes)).problem, problem);
}

void TestSound::a_damaged_file_fails_alone()
{
    QFETCH(QByteArray, bytes);
    for (qsizetype i = bytes.size() / 3; i < bytes.size(); i += 7) {
        bytes[i] = char(i);
    }
    SoundStream stream(write(bytes), 0);
    std::vector<float> piece(size_t(second) * soundChannels);
    const auto isDone = [&] {
        stream.take(piece.data(), second);
        return stream.isAtEnd();
    };
    QTRY_VERIFY(isDone());
}

void TestSound::a_file_is_played_to_its_end()
{
    SoundPlayer player;
    player.setFile(MediaSide::Left, write(sound_samples::mp3));
    const QSignalSpy failed(&player, &SoundPlayer::fileFailed);
    player.play(MediaSide::Left);
    QTRY_VERIFY(player.length(MediaSide::Left).value_or(0) >= 1500);
    player.seek(MediaSide::Left, 1300);
    QTRY_COMPARE(player.state(MediaSide::Left), SoundPlayer::State::Stopped);
    QCOMPARE(player.position(MediaSide::Left), 0);
    QCOMPARE(failed.size(), 0);
}

void TestSound::a_slider_dragged_to_the_end_ends_the_sound()
{
    SoundPlayer player;
    player.setFile(MediaSide::Left, write(sound_samples::mp3));
    player.play(MediaSide::Left);
    QTRY_VERIFY(player.length(MediaSide::Left).value_or(0) >= 1500);
    player.seek(MediaSide::Left, *player.length(MediaSide::Left));
    QTRY_COMPARE(player.state(MediaSide::Left), SoundPlayer::State::Stopped);
}

void TestSound::a_file_that_is_cut_off_is_told()
{
    SoundPlayer player;
    player.setFile(MediaSide::Left, write(sound_samples::m4a.first(sound_samples::m4a.size() - 1900)));
    const QSignalSpy failed(&player, &SoundPlayer::fileFailed);
    player.play(MediaSide::Left);
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("The sound of this file is damaged."));
}

void TestSound::the_other_side_goes_on_at_the_same_place()
{
    SoundPlayer player;
    player.setFile(MediaSide::Left, write(sound_samples::mp3));
    player.setFile(MediaSide::Right, write(sound_samples::mp3));
    player.play(MediaSide::Left);
    QTRY_VERIFY(player.position(MediaSide::Left) > 300);
    player.play(MediaSide::Right);
    QCOMPARE(player.state(MediaSide::Left), SoundPlayer::State::Paused);
    const qint64 place = player.position(MediaSide::Left);
    QVERIFY(player.position(MediaSide::Right) >= 300 && player.position(MediaSide::Right) <= place);
    QTRY_VERIFY(player.position(MediaSide::Right) > place);
    player.playBoth();
    QCOMPARE(player.position(MediaSide::Left), player.position(MediaSide::Right));
}

void TestSound::a_file_deleted_while_it_plays_is_told_when_it_is_needed_again()
{
    SoundPlayer player;
    const QString path = write(sound_samples::mp3);
    player.setFile(MediaSide::Left, path);
    const QSignalSpy failed(&player, &SoundPlayer::fileFailed);
    player.play(MediaSide::Left);
    QTRY_VERIFY(player.position(MediaSide::Left) > 0);
    QVERIFY(QFile::remove(path));
    QTest::qWait(100);
    QCOMPARE(player.state(MediaSide::Left), SoundPlayer::State::Playing);
    player.seek(MediaSide::Left, 100);
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), makeFileError(FileErrorKind::NotFound, path).reason);
}

// The test is the child that decodes too.
int main(int argc, char* argv[])
{
    if (const std::optional<int> ended = runSoundChild(argc, argv)) {
        return *ended;
    }
    QCoreApplication application(argc, argv);
    TestSound test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_sound.moc"
