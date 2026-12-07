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
#include "frame/session_store.h"
#include "frame/window_manager.h"
#include "picturecompare/picture_command_ids.h"
#include "picturecompare/picture_compare_view.h"
#include "picturecompare/picture_controls.h"
#include "picturecompare/picture_info_dialog.h"
#include "picturecompare/picture_metadata_tree.h"
#include "picturecompare/picture_pane.h"
#include "picturecompare/picture_replacement_dialog.h"
#include "picturecompare/picture_settings_tabs.h"
#include "picturecompare/picture_side_panel.h"

#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QMessageBox>
#include <QPainter>
#include <QSettings>
#include <QSlider>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QToolButton>
#include <QtTest>

#include <unistd.h>

// --- Version ------------------------------------------------------------
// test_picture_compare.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

using namespace chrono_compare;

namespace ids = chrono_compare::picture_command_ids;

namespace {

// Something like a photo: no two places are the same.
QImage photo(QSize size)
{
    QImage image(size, QImage::Format_RGB32);
    for (int y = 0; y < size.height(); ++y) {
        for (int x = 0; x < size.width(); ++x) {
            image.setPixel(x, y, qRgb(x * 2 % 256, y * 3 % 256, (x * 7 + y * 5) % 256));
        }
    }
    return image;
}

} // namespace

class TestPictureCompare : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup() { m_manager.reset(); }
    void two_pictures_are_compared_and_the_tolerance_is_moved();
    void a_cropped_picture_is_dragged_into_place();
    void a_turned_copy_is_turned_back();
    void a_smaller_copy_is_scaled();
    void the_panes_zoom_and_scroll_together();
    void the_last_pixel_can_be_scrolled_to();
    void the_pixel_under_the_pointer_is_told();
    void every_usual_kind_of_file_is_read();
    void a_missing_and_a_damaged_file_are_named();
    void a_file_that_states_a_huge_size_is_refused();
    void the_clipboard_is_compared();
    void the_metadata_are_compared_or_ignored();
    void the_sides_are_swapped_and_the_files_reloaded();
    void a_changed_file_is_asked_about();
    void a_pane_is_shown_full_screen();
    void the_replacements_go_through_their_tab();
    void the_session_keeps_its_settings();

private:
    void openFiles(const QString& left, const QString& right);
    void waitCompared();
    QString path(const QString& name) const { return m_folder->filePath(name); }
    QString write(const QString& name, const QImage& image) const;
    PictureSession& session() const { return m_view->session(); }

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow* m_window = nullptr;
    PictureCompareView* m_view = nullptr;
};

void TestPictureCompare::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

void TestPictureCompare::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_manager = std::make_unique<WindowManager>(path(QStringLiteral("settings.ini")));
    m_window = m_manager->openWindow();
    m_window->resize(1000, 700);
}

QString TestPictureCompare::write(const QString& name, const QImage& image) const
{
    return image.save(path(name)) ? path(name) : QString();
}

void TestPictureCompare::openFiles(const QString& left, const QString& right)
{
    const SessionRecord record{.type = SessionType::PictureCompare, .paths = {left, right}};
    m_view = qobject_cast<PictureCompareView*>(
        m_manager->openSession(record, SessionOrigin::Home, m_window->currentView()));
    QVERIFY(m_view != nullptr);
    waitCompared();
}

void TestPictureCompare::waitCompared()
{
    QVERIFY(QTest::qWaitFor(
        [this] { return session().isCompared() && !session().isComparing() && !session().isLoading(); }));
}

void TestPictureCompare::two_pictures_are_compared_and_the_tolerance_is_moved()
{
    const QImage left = photo({80, 60});
    QImage right = left;
    right.setPixel(3, 4, left.pixel(3, 4) ^ 0x000010);
    right.setPixel(5, 6, left.pixel(5, 6) ^ 0x800000);
    openFiles(write(QStringLiteral("a.png"), left), write(QStringLiteral("b.png"), right));
    QCOMPARE(session().difference().same, 80 * 60 - 2);
    QCOMPARE(session().difference().similar, 1);
    QCOMPARE(session().difference().different, 1);
    QCOMPARE(session().result(), PictureSession::Result::Important);
    QCOMPARE(m_view->statusTexts().first().text, QStringLiteral("Important differences"));
    QCOMPARE(m_view->panel(PictureSide::Left).sizeText(), QStringLiteral("80 x 60 x 24"));

    m_view->controls().toleranceSlider()->setValue(200);
    waitCompared();
    QCOMPARE(session().result(), PictureSession::Result::Unimportant);
    m_view->runCommand(ids::ignoreUnimportant, true);
    waitCompared();
    QCOMPARE(session().result(), PictureSession::Result::Same);

    m_view->runCommand(ids::rangeMode, true);
    waitCompared();
    QCOMPARE(session().difference().picture.at(0, 0), 0xff000000);
    QCOMPARE(session().difference().picture.at(5, 6), 0xff808000);
    m_view->runCommand(ids::blendMode, true);
    m_view->runCommand(ids::blendToggle, false);
    waitCompared();
    QCOMPARE(session().settings().blendPercent, 0);
    QCOMPARE(session().difference().picture.at(5, 6), right.pixel(5, 6));
}

void TestPictureCompare::a_cropped_picture_is_dragged_into_place()
{
    const QImage left = photo({200, 160});
    openFiles(write(QStringLiteral("a.png"), left), write(QStringLiteral("b.png"), left.copy(40, 30, 90, 70)));
    m_view->runCommand(ids::actualSize, false);
    QWidget* pane = m_view->differencePane().viewport();
    QTRY_VERIFY(pane->width() > 0);
    const QPoint from = m_view->differencePane().toScreen(QPointF(20, 20)).toPoint();
    QTest::mousePress(pane, Qt::LeftButton, {}, from);
    QTest::mouseMove(pane, from + QPoint(38, 30));
    QTest::mouseRelease(pane, Qt::LeftButton, {}, from + QPoint(38, 30));
    QCOMPARE(session().offset(), QPoint(38, 30));
    m_view->differencePane().setFocus();
    QTest::keyClick(&m_view->differencePane(), Qt::Key_Right);
    QTest::keyClick(&m_view->differencePane(), Qt::Key_Right);
    QCOMPARE(m_view->controls().offsetButton()->text(), QStringLiteral("(40,30)"));
    waitCompared();
    QCOMPARE(session().difference().same, 90 * 70);
    m_view->controls().offsetButton()->click();
    waitCompared();
    QCOMPARE(session().offset(), QPoint());
    QVERIFY(session().difference().different > 0);
}

void TestPictureCompare::a_turned_copy_is_turned_back()
{
    const QImage left = photo({50, 30});
    openFiles(write(QStringLiteral("a.png"), left),
              write(QStringLiteral("b.png"), left.transformed(QTransform().rotate(90)).transformed(QTransform::fromScale(-1, 1))));
    QVERIFY(session().difference().rightOnly > 0);
    m_view->pane(PictureSide::Right).setFocus();
    m_view->runCommand(ids::flipHorizontally, false);
    m_view->runCommand(ids::rotateLeft, false);
    waitCompared();
    QCOMPARE(session().result(), PictureSession::Result::Same);
}

void TestPictureCompare::a_smaller_copy_is_scaled()
{
    QImage left(100, 80, QImage::Format_RGB32);
    left.fill(Qt::darkGreen);
    openFiles(write(QStringLiteral("a.png"), left), write(QStringLiteral("b.png"), left.scaled(50, 40)));
    QCOMPARE(session().difference().leftOnly, 100 * 80 - 50 * 40);
    m_view->runCommand(ids::autoScale, true);
    waitCompared();
    QCOMPARE(session().result(), PictureSession::Result::Same);
    QCOMPARE(session().pixels(PictureSide::Right).size(), QSize(100, 80));
}

void TestPictureCompare::the_panes_zoom_and_scroll_together()
{
    const QImage left = photo({600, 500});
    openFiles(write(QStringLiteral("a.png"), left), write(QStringLiteral("b.png"), left));
    QVERIFY(m_view->pictureViewport().isFitting());
    QVERIFY(m_view->pictureViewport().zoom() < 1);
    for (int i = 0; i < 30; ++i) {
        m_view->runCommand(ids::zoomIn, false);
    }
    QCOMPARE(m_view->pictureViewport().zoom(), PictureViewport::largestZoom);
    QCOMPARE(m_view->controls().zoomSlider()->value(), m_view->controls().zoomSlider()->maximum());
    m_view->pictureViewport().setZoom(4);
    QWidget* pane = m_view->pane(PictureSide::Left).viewport();
    const QPoint middle = pane->rect().center();
    QTest::mousePress(pane, Qt::LeftButton, {}, middle);
    QTest::mouseMove(pane, middle - QPoint(40, 20));
    QTest::mouseRelease(pane, Qt::LeftButton, {}, middle - QPoint(40, 20));
    QCOMPARE(m_view->pictureViewport().center(), QRectF(0, 0, 600, 500).center() + QPointF(10, 5));
    const auto seen = [this](PictureSide side) {
        PicturePane& shown = m_view->pane(side);
        return shown.toPicture(QRectF(shown.viewport()->rect()).center());
    };
    QVERIFY((seen(PictureSide::Left) - seen(PictureSide::Right)).manhattanLength() <= 1);
    m_view->runCommand(ids::fitToWindow, true);
    QVERIFY(m_view->pictureViewport().zoom() < 1);
}

void TestPictureCompare::the_last_pixel_can_be_scrolled_to()
{
    const QImage picture(300, 300, QImage::Format_RGB32);
    openFiles(write(QStringLiteral("a.png"), picture), write(QStringLiteral("b.png"), picture));
    m_view->pictureViewport().setZoom(4);
    QCoreApplication::processEvents();
    const PicturePane& pane = m_view->pane(PictureSide::Left);
    for (const auto& [bar, room] : {std::pair(pane.horizontalScrollBar(), pane.viewport()->width()),
                                    std::pair(pane.verticalScrollBar(), pane.viewport()->height())}) {
        QVERIFY(bar->isVisible());
        QCOMPARE(bar->pageStep(), room);
        QCOMPARE(bar->maximum() + room, qCeil(4 * 300 / pane.devicePixelRatioF()));
    }
}

void TestPictureCompare::the_pixel_under_the_pointer_is_told()
{
    QImage left(20, 20, QImage::Format_RGB32);
    left.fill(QColor(0x102030));
    QImage right = left;
    right.fill(QColor(0xff8000));
    openFiles(write(QStringLiteral("a.png"), left), write(QStringLiteral("b.png"), right));
    PicturePane& pane = m_view->pane(PictureSide::Left);
    QTest::mouseMove(pane.viewport(), pane.toScreen(QPointF(7.5, 3.5)).toPoint());
    QCOMPARE(m_view->controls().placeText(), QStringLiteral("(7,3)"));
    QCOMPARE(m_view->controls().colorText(true), QStringLiteral("#102030\n16, 32, 48"));
    QCOMPARE(m_view->controls().colorText(false), QStringLiteral("#FF8000\n255, 128, 0"));
}

void TestPictureCompare::every_usual_kind_of_file_is_read()
{
    const QImage image = photo({40, 30});
    openFiles(write(QStringLiteral("a.png"), image), write(QStringLiteral("b.bmp"), image));
    QCOMPARE(session().result(), PictureSession::Result::Same);
    for (const char* kind : {"jpg", "tiff", "webp", "ico"}) {
        if (!QImageReader::supportedImageFormats().contains(kind)) {
            continue;
        }
        const QString name = QStringLiteral("c.") + QLatin1String(kind);
        session().open(PictureSide::Right, write(name, image));
        waitCompared();
        QVERIFY2(session().hasPicture(PictureSide::Right), kind);
    }
    // A GIF of one red pixel.
    QFile gif(path(QStringLiteral("d.gif")));
    QVERIFY(gif.open(QIODevice::WriteOnly));
    gif.write(QByteArray::fromHex("47494638396101000100800000ff0000ffffff2c00000000010001000002024401003b"));
    gif.close();
    session().open(PictureSide::Right, gif.fileName());
    waitCompared();
    QCOMPARE(session().pixels(PictureSide::Right).at(0, 0), 0xffff0000);
}

void TestPictureCompare::a_missing_and_a_damaged_file_are_named()
{
    QVERIFY(!write(QStringLiteral("a.png"), photo({300, 300})).isEmpty());
    QFile whole(path(QStringLiteral("a.png")));
    QVERIFY(whole.open(QIODevice::ReadOnly));
    QFile text(path(QStringLiteral("b.png")));
    QVERIFY(text.open(QIODevice::WriteOnly));
    text.write("no picture");
    text.close();
    openFiles(path(QStringLiteral("none.png")), text.fileName());
    QCOMPARE(m_view->paneMessage(PictureSide::Right), QStringLiteral("The file is not a picture that can be read."));
    QVERIFY(!m_view->paneMessage(PictureSide::Left).isEmpty());
    QVERIFY(!session().result());
    // A download that broke off.
    QFile half(path(QStringLiteral("c.png")));
    QVERIFY(half.open(QIODevice::WriteOnly));
    half.write(whole.read(whole.size() / 2));
    half.close();
    session().open(PictureSide::Right, half.fileName());
    waitCompared();
    QVERIFY(session().hasPicture(PictureSide::Right) || !m_view->paneMessage(PictureSide::Right).isEmpty());
}

void TestPictureCompare::a_file_that_states_a_huge_size_is_refused()
{
    QFile file(path(QStringLiteral("a.gif")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray::fromHex("474946383961ffffffff800000ff0000ffffff2c00000000ffffffff000002024401003b"));
    file.close();
    openFiles(file.fileName(), write(QStringLiteral("b.png"), photo({4, 4})));
    QCOMPARE(m_view->paneMessage(PictureSide::Left),
             QStringLiteral("The picture is too large to be shown (65535 x 65535 pixels)."));
}

void TestPictureCompare::the_clipboard_is_compared()
{
    const QImage image = photo({30, 30});
    openFiles(write(QStringLiteral("a.png"), image), {});
    QVERIFY(!session().result());
    QApplication::clipboard()->setImage(image);
    m_view->pane(PictureSide::Right).setFocus();
    m_view->runCommand(ids::openClipboard, false);
    QTRY_VERIFY(session().hasPicture(PictureSide::Right));
    waitCompared();
    QCOMPARE(session().result(), PictureSession::Result::Same);
    m_view->pane(PictureSide::Left).setFocus();
    m_view->runCommand(ids::copy, false);
    QCOMPARE(QApplication::clipboard()->image().size(), image.size());
}

void TestPictureCompare::the_metadata_are_compared_or_ignored()
{
    QImage left = photo({10, 10});
    QImage right = left;
    left.setText(QStringLiteral("Author"), QStringLiteral("Ann"));
    right.setText(QStringLiteral("Author"), QStringLiteral("Ben"));
    openFiles(write(QStringLiteral("a.png"), left), write(QStringLiteral("b.png"), right));
    QCOMPARE(session().metadata().size(), 1);
    QCOMPARE(session().result(), PictureSession::Result::Important);
    QVERIFY(m_view->metadataTree().isVisibleTo(m_view));
    m_view->metadataTree().selectAll();
    QVERIFY(m_view->metadataTree().selectedText().contains(QStringLiteral("Author\tAnn\tBen")));
    m_view->runCommand(ids::compareMetadata, false);
    QCOMPARE(session().result(), PictureSession::Result::Same);
    QVERIFY(!m_view->metadataTree().isVisibleTo(m_view));
}

void TestPictureCompare::the_sides_are_swapped_and_the_files_reloaded()
{
    const QImage left = photo({40, 40});
    openFiles(write(QStringLiteral("a.png"), left), write(QStringLiteral("b.png"), left.copy(5, 0, 20, 20)));
    session().setOffset({5, 0});
    waitCompared();
    m_view->runCommand(ids::swapSides, false);
    QCOMPARE(session().offset(), QPoint(-5, 0));
    waitCompared();
    QCOMPARE(session().file(PictureSide::Left).path, path(QStringLiteral("b.png")));
    QCOMPARE(session().difference().same, 400);
    QVERIFY(left.copy(0, 0, 20, 20).save(path(QStringLiteral("b.png"))));
    m_view->runCommand(ids::reload, false);
    waitCompared();
    QVERIFY(session().difference().same < 400);
}

void TestPictureCompare::a_changed_file_is_asked_about()
{
    const QImage image = photo({20, 20});
    openFiles(write(QStringLiteral("a.png"), image), write(QStringLiteral("b.png"), photo({30, 30})));
    QVERIFY(image.save(path(QStringLiteral("b.png"))));
    session().checkDisk();
    QTRY_VERIFY(m_view->findChild<QMessageBox*>() != nullptr);
    m_view->findChild<QMessageBox*>()->button(QMessageBox::Yes)->click();
    QTRY_COMPARE(session().file(PictureSide::Right).pixels.width(), 20);
    waitCompared();
    QCOMPARE(session().result(), PictureSession::Result::Same);
}

void TestPictureCompare::a_pane_is_shown_full_screen()
{
    openFiles(write(QStringLiteral("a.png"), photo({20, 20})), write(QStringLiteral("b.png"), photo({20, 20})));
    m_view->runCommand(ids::fullScreen, false);
    QVERIFY(m_view->fullScreenPane() != nullptr && m_view->fullScreenPane()->isFullScreen());
    QTest::keyClick(m_view->fullScreenPane(), Qt::Key_Escape);
    QTRY_VERIFY(m_view->fullScreenPane() == nullptr);
}

void TestPictureCompare::the_replacements_go_through_their_tab()
{
    QImage left(10, 10, QImage::Format_RGB32);
    left.fill(Qt::red);
    QImage right = left;
    right.fill(Qt::blue);
    openFiles(write(QStringLiteral("a.png"), left), write(QStringLiteral("b.png"), right));
    QCOMPARE(session().result(), PictureSession::Result::Important);
    const PictureReplacementDialog dialog({0xff0000, 0x0000ff, PictureReplacement::Side::Left});
    SessionRecord record = m_view->sessionRecord();
    PictureSettings settings = pictureSettingsOf(record);
    settings.replacements = {dialog.replacement()};
    storePictureSettings(record, settings);
    PictureReplacementsTab tab;
    tab.load(record);
    tab.store(record);
    m_view->applyRecord(record);
    waitCompared();
    QCOMPARE(session().result(), PictureSession::Result::Unimportant);
}

void TestPictureCompare::the_session_keeps_its_settings()
{
    openFiles(write(QStringLiteral("a.png"), photo({20, 20})), write(QStringLiteral("b.png"), photo({20, 20})));
    m_view->controls().toleranceSlider()->setValue(60);
    m_view->runCommand(ids::autoScale, true);
    const SessionRecord record = m_view->sessionRecord();
    QCOMPARE(record.paths.size(), 2);
    QCOMPARE(pictureSettingsOf(record).tolerance, 60);
    QVERIFY(pictureSettingsOf(record).autoScale);
    const PictureInfoDialog info(session());
    QVERIFY(!info.windowTitle().isEmpty());
}

QTEST_MAIN(TestPictureCompare)
#include "test_picture_compare.moc"
