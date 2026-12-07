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
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "mediacompare/media_command_ids.h"
#include "mediacompare/media_compare_view.h"
#include "mediacompare/media_cover.h"
#include "mediacompare/media_details.h"
#include "mediacompare/media_play_bar.h"
#include "mediacompare/media_settings_tabs.h"
#include "mediaplay/sound_child.h"
#include "settings/settings_section_registry.h"
#include "settings/theme.h"
#include "text/text_colors.h"
#include "text/text_pane.h"

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QComboBox>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_media_compare.cpp 0.2.33

// --- Version history ----------------------------------------------------
// v0.2.33: The details follow the theme
// v0.2.30: Playing
// v0.2.25: Initial release

using namespace chrono_compare;

namespace ids = chrono_compare::media_command_ids;

namespace {

QByteArray number(quint32 value, int bytes)
{
    QByteArray result;
    for (int i = bytes - 1; i >= 0; --i) {
        result.append(char(value >> (8 * i)));
    }
    return result;
}

QByteArray frame(const char* name, const QByteArray& content)
{
    return name + number(quint32(content.size()), 4) + number(0, 2) + content;
}

QByteArray text(const char* name, const QByteArray& value)
{
    return frame(name, QByteArray(1, '\3') + value);
}

QByteArray picture(const QColor& color)
{
    QImage image(40, 30, QImage::Format_RGB32);
    image.fill(color);
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return frame("APIC", QByteArray("\0image/png\0\3\0", 13) + buffer.data());
}

// 50 frames of sound with nothing in them.
QByteArray mp3(const QByteArray& frames, char soundByte = 0)
{
    QByteArray size;
    for (int i = 3; i >= 0; --i) {
        size.append(char((frames.size() >> (7 * i)) & 0x7f));
    }
    QByteArray sound = (QByteArray("\xff\xfb\x90\x00", 4) + QByteArray(413, '\0')).repeated(50);
    sound[1000] = soundByte;
    return QByteArray("ID3\3\0\0", 6) + size + frames + sound;
}

QByteArray leftFile()
{
    return mp3(text("TIT2", "A song") + text("TPE1", "Somebody") + text("TYER", "2003") + text("COMM", "eng")
               + picture(Qt::red));
}

QByteArray rightFile()
{
    return mp3(text("TIT2", "A song") + text("TPE1", "Someone") + text("TCON", "Pop") + text("TYER", "2003")
               + picture(Qt::blue));
}

} // namespace

class TestMediaCompare : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup() { m_manager.reset(); }
    void two_files_are_compared_and_the_differences_visited();
    void the_filters_show_what_they_say();
    void an_item_marked_unimportant_no_longer_counts();
    void items_are_copied_and_found();
    void the_covers_of_both_files_are_shown();
    void files_that_differ_in_the_sound_only_are_told();
    void a_missing_file_and_a_damaged_one_are_told();
    void the_files_are_swapped_and_reloaded();
    void a_changed_file_is_reloaded_when_the_person_says_so();
    void the_settings_go_through_the_tabs();
    void the_colors_are_kept_for_each_theme();
    void the_details_follow_the_theme();
    void a_file_is_played_paused_and_stopped();
    void both_files_are_played_at_the_same_place();
    void a_file_that_cannot_be_played_is_told();
    void the_tab_is_closed_while_it_plays();

private:
    void openFiles(const QByteArray& left, const QByteArray& right);
    QString write(const QString& name, const QByteArray& bytes) const;
    QString rows() const;
    QString status() const { return m_view->statusTexts().at(0).text; }
    bool run(const QString& id) { return m_view->runCommand(id, true); }

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow* m_window = nullptr;
    MediaCompareView* m_view = nullptr;
};

void TestMediaCompare::initTestCase()
{
    setUpApplication();
    setSoundDevice(SoundDevice::Silent);
    QApplication::setQuitOnLastWindowClosed(false);
}

QString TestMediaCompare::write(const QString& name, const QByteArray& bytes) const
{
    QFile file(m_folder->filePath(name));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? file.fileName() : QString();
}

void TestMediaCompare::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_manager = std::make_unique<WindowManager>(m_folder->filePath(QStringLiteral("settings.ini")));
    m_window = m_manager->openWindow();
    openFiles(leftFile(), rightFile());
}

void TestMediaCompare::openFiles(const QByteArray& left, const QByteArray& right)
{
    const SessionRecord record{.type = SessionType::MediaCompare,
                               .paths = {write(QStringLiteral("left.mp3"), left),
                                         write(QStringLiteral("right.mp3"), right)}};
    m_view = qobject_cast<MediaCompareView*>(
        m_manager->openSession(record, SessionOrigin::Home, m_window->currentView()));
    QVERIFY(m_view != nullptr);
    QTRY_VERIFY(m_view->session().isFinished());
}

// The names of the rows that are shown.
QString TestMediaCompare::rows() const
{
    const MediaRowModel& model = m_view->tree(MediaSide::Left).rows();
    QStringList names;
    for (int i = 0; i < model.shownCount(); ++i) {
        names.append(model.shown(i).field().caption);
    }
    return names.join(QStringLiteral(", "));
}

void TestMediaCompare::two_files_are_compared_and_the_differences_visited()
{
    QCOMPARE(status(), QStringLiteral("Important differences"));
    run(ids::nextDifference);
    QCOMPARE(m_view->tree(MediaSide::Left).currentIndex().data().toString(), QStringLiteral("Artist"));
    QCOMPARE(m_view->details().text(MediaSide::Left), QStringLiteral("Somebody"));
    QCOMPARE(m_view->details().text(MediaSide::Right), QStringLiteral("Someone"));
    QCOMPARE(m_view->tree(MediaSide::Right).currentIndex().data().toString(), QStringLiteral("Artist"));
    run(ids::nextDifference);
    QCOMPARE(m_view->tree(MediaSide::Right).currentIndex().data().toString(), QStringLiteral("Genre"));
    run(ids::previousDifference);
    run(ids::previousDifference);
    QCOMPARE(m_view->messageText(), QStringLiteral("No more differences were found."));
}

void TestMediaCompare::the_filters_show_what_they_say()
{
    run(ids::showDifferences);
    QCOMPARE(rows(), QStringLiteral("Artist, Genre, Comment, Picture (Front cover)"));
    run(ids::showSame);
    QVERIFY(rows().startsWith(QStringLiteral("Title, Recording year, Data, Length")));
    run(ids::showNone);
    QCOMPARE(rows(), QString());
    run(ids::showAll);
    QCOMPARE(rows().count(QLatin1Char(',')), 10);
}

void TestMediaCompare::an_item_marked_unimportant_no_longer_counts()
{
    while (m_view->commandState(ids::itemIsImportant)->checked || m_view->currentPlace() < 0) {
        run(ids::showDifferences);
        for (int i = 0; i < 4; ++i) {
            m_view->tree(MediaSide::Left).setCurrentIndex(m_view->tree(MediaSide::Left).rows().indexOfShown(i));
            run(ids::itemIsImportant);
            QTRY_VERIFY(m_view->session().isFinished());
        }
    }
    QCOMPARE(status(), QStringLiteral("Unimportant differences"));
    run(ids::ignoreUnimportant);
    QCOMPARE(rows(), QString());
    run(ids::ignoreUnimportant);
    QCOMPARE(mediaSettingsOf(m_view->sessionRecord()).unimportantFields.size(), 4);
}

void TestMediaCompare::items_are_copied_and_found()
{
    m_view->findPanel().open();
    m_view->findPanel().setText(QStringLiteral("some"));
    emit m_view->findPanel().findRequested(true);
    QCOMPARE(m_view->activeSide(), MediaSide::Left);
    emit m_view->findPanel().findRequested(true);
    QCOMPARE(m_view->activeSide(), MediaSide::Right);
    run(ids::copy);
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("Artist\tSomeone\n"));
    m_view->findPanel().setText(QStringLiteral("not there"));
    emit m_view->findPanel().findRequested(true);
    QCOMPARE(m_view->findPanel().messageText(), QStringLiteral("\"not there\" was not found."));
    run(ids::selectAll);
    run(ids::copy);
    QCOMPARE(QApplication::clipboard()->text().section(QLatin1Char('\n'), 0, 3),
             QStringLiteral("Title\tA song\nArtist\tSomeone\nGenre\tPop\nRecording year\t2003"));
}

void TestMediaCompare::the_covers_of_both_files_are_shown()
{
    QVERIFY(!m_view->panel(MediaSide::Left).cover().isHidden());
    QTRY_COMPARE(m_view->panel(MediaSide::Left).cover().pictureSize(), QSize(40, 30));
    QTRY_COMPARE(m_view->panel(MediaSide::Right).cover().pictureSize(), QSize(40, 30));
    openFiles(mp3(text("TIT2", "x")), mp3(text("TIT2", "x")));
    QVERIFY(m_view->panel(MediaSide::Left).cover().isHidden());
    QCOMPARE(status(), QStringLiteral("Same"));
}

void TestMediaCompare::files_that_differ_in_the_sound_only_are_told()
{
    openFiles(mp3(text("TIT2", "x"), 1), mp3(text("TIT2", "x"), 2));
    QCOMPARE(status(), QStringLiteral("Important differences"));
    run(ids::showDifferences);
    QCOMPARE(rows(), QStringLiteral("Data"));
}

void TestMediaCompare::a_missing_file_and_a_damaged_one_are_told()
{
    m_view->session().open(MediaSide::Left, m_folder->filePath(QStringLiteral("gone.mp3")));
    m_view->session().open(MediaSide::Right, write(QStringLiteral("cut.mp3"), rightFile().first(60)));
    QTRY_VERIFY(m_view->session().isCompared());
    QVERIFY(!m_view->panel(MediaSide::Left).messageText().isEmpty());
    QVERIFY(m_view->panel(MediaSide::Right).messageText().contains(QStringLiteral("cut off")));
    QVERIFY(rows().startsWith(QStringLiteral("Title, Artist")));
    QCOMPARE(status(), QString());
}

void TestMediaCompare::the_files_are_swapped_and_reloaded()
{
    run(ids::swapSides);
    QTRY_VERIFY(m_view->session().isFinished());
    QVERIFY(m_view->sessionRecord().paths.at(0).endsWith(QStringLiteral("right.mp3")));
    run(ids::nextDifference);
    QCOMPARE(m_view->details().text(MediaSide::Left), QStringLiteral("Someone"));
    write(QStringLiteral("right.mp3"), leftFile());
    run(ids::reload);
    QTRY_COMPARE(status(), QStringLiteral("Same"));
}

void TestMediaCompare::a_changed_file_is_reloaded_when_the_person_says_so()
{
    write(QStringLiteral("right.mp3"), leftFile() + "more");
    m_view->session().checkDisk();
    QMessageBox* question = nullptr;
    QTRY_VERIFY((question = m_view->findChild<QMessageBox*>()) != nullptr);
    question->button(QMessageBox::Yes)->click();
    QTRY_VERIFY(m_view->session().file(MediaSide::Right).stamp.size == leftFile().size() + 4);
}

void TestMediaCompare::the_settings_go_through_the_tabs()
{
    SessionRecord record = m_view->sessionRecord();
    MediaSettings settings;
    settings.unimportantFields = {QStringLiteral("artist"), QStringLiteral("private:WM/Example")};
    settings.description = QStringLiteral("About it");
    storeMediaSettings(record, settings);
    SessionRecord stored;
    for (SessionSettingsTab* tab : createMediaSettingsTabs()) {
        tab->load(record);
        tab->store(stored);
        delete tab;
    }
    QCOMPARE(stored.paths, record.paths);
    QCOMPARE(mediaSettingsOf(stored), settings);
    m_view->applyRecord(stored);
    QTRY_VERIFY(m_view->session().isFinished());
    QCOMPARE(m_view->tree(MediaSide::Left).rows().shown(1).kind, DifferenceKind::Unimportant);
}

void TestMediaCompare::the_colors_are_kept_for_each_theme()
{
    QPalette dark;
    dark.setColor(QPalette::Base, Qt::black);
    dark.setColor(QPalette::Text, Qt::white);
    QPalette light;
    light.setColor(QPalette::Base, Qt::white);
    light.setColor(QPalette::Text, Qt::black);
    MediaColors colors = MediaColors::standard(dark);
    colors.orphanBackground = Qt::green;
    colors.save(m_manager->settings(), dark);
    QCOMPARE(MediaColors::load(m_manager->settings(), dark).orphanBackground, QColor(Qt::green));
    QCOMPARE(MediaColors::load(m_manager->settings(), light).orphanBackground,
             MediaColors::standard(light).orphanBackground);
}

void TestMediaCompare::the_details_follow_the_theme()
{
    openFiles(mp3(text("TIT2", "x")), mp3(text("TIT2", "y")));
    const QPalette before = QApplication::palette();
    const auto lightness = [this](const QPalette& palette) {
        QApplication::setPalette(palette);
        QCoreApplication::sendPostedEvents();
        return m_view->details().pane(0).colors().style(TextElement::DefaultText).background.lightness();
    };
    const int light = lightness(lightPalette());
    const int dark = lightness(darkPalette());
    const int again = lightness(lightPalette());
    QApplication::setPalette(before);
    QVERIFY(light > 200);
    QVERIFY(dark < 80);
    QCOMPARE(again, light);
}

void TestMediaCompare::a_file_is_played_paused_and_stopped()
{
    const MediaPlayBar& bar = m_view->panel(MediaSide::Left).playBar();
    QCOMPARE(bar.timeText(), QStringLiteral("0:00"));
    QVERIFY(m_view->commandState(ids::play)->enabled);
    run(ids::play);
    QTRY_COMPARE(bar.timeText(), QStringLiteral("0:00 / 0:01"));
    QTRY_VERIFY(m_view->player().position(MediaSide::Left) > 100);
    bar.playButton().click(); // Pause
    QCOMPARE(m_view->player().state(MediaSide::Left), SoundPlayer::State::Paused);
    const qint64 place = m_view->player().position(MediaSide::Left);
    QCOMPARE(bar.slider().value(), int(place));
    QTest::qWait(150);
    QCOMPARE(m_view->player().position(MediaSide::Left), place);
    bar.slider().triggerAction(QSlider::SliderSingleStepAdd);
    QCOMPARE(m_view->player().position(MediaSide::Left), place + 1000);
    bar.playButton().click();
    QTRY_VERIFY(m_view->player().position(MediaSide::Left) > place + 1000);
    bar.stopButton().click();
    QCOMPARE(m_view->player().state(MediaSide::Left), SoundPlayer::State::Stopped);
    QCOMPARE(bar.slider().value(), 0);
}

void TestMediaCompare::both_files_are_played_at_the_same_place()
{
    run(ids::playBoth);
    QTRY_VERIFY(m_view->player().position(MediaSide::Right) > 100);
    QCOMPARE(m_view->player().state(MediaSide::Left), SoundPlayer::State::Playing);
    run(ids::playBoth); // pauses them
    QCOMPARE(m_view->player().position(MediaSide::Left), m_view->player().position(MediaSide::Right));
    QCOMPARE(m_view->player().state(MediaSide::Right), SoundPlayer::State::Paused);
    run(ids::play);
    m_view->panel(MediaSide::Right).playBar().playButton().click();
    QCOMPARE(m_view->player().state(MediaSide::Left), SoundPlayer::State::Paused);
    QCOMPARE(m_view->player().state(MediaSide::Right), SoundPlayer::State::Playing);
    run(ids::reload);
    QCOMPARE(m_view->player().state(MediaSide::Right), SoundPlayer::State::Stopped);
}

void TestMediaCompare::a_file_that_cannot_be_played_is_told()
{
    QVERIFY(QFile::remove(m_folder->filePath(QStringLiteral("left.mp3"))));
    run(ids::play);
    QTRY_VERIFY(m_view->messageText().startsWith(QStringLiteral("Left file: ")));
    QCOMPARE(m_view->player().state(MediaSide::Left), SoundPlayer::State::Stopped);
    setSoundDevice(SoundDevice::None);
    run(ids::playBoth);
    setSoundDevice(SoundDevice::Silent);
    QTRY_COMPARE(m_view->messageText(), QStringLiteral("There is no sound device that can be used."));
}

void TestMediaCompare::the_tab_is_closed_while_it_plays()
{
    run(ids::playBoth);
    QTRY_VERIFY(m_view->player().position(MediaSide::Left) > 0);
    m_manager.reset();
}

// The test is the child that decodes too.
int main(int argc, char* argv[])
{
    if (const std::optional<int> ended = runSoundChild(argc, argv)) {
        return *ended;
    }
    QApplication application(argc, argv);
    TestMediaCompare test;
    return QTest::qExec(&test, argc, argv);
}
#include "test_media_compare.moc"
