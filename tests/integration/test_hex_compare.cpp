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
#include "hex/hex_command_ids.h"
#include "hex/hex_compare_view.h"
#include "hex/hex_colors.h"
#include "hex/hex_cursor.h"
#include "hex/hex_find_panel.h"
#include "hex/hex_metrics.h"
#include "hex/hex_pane.h"
#include "hex/hex_settings_tabs.h"
#include "hex/hex_side_panel.h"
#include "sessions/session_settings_dialog.h"
#include "settings/program_scale.h"
#include "text/text_view_options.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFile>
#include <QMessageBox>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_hex_compare.cpp 0.1.24

// --- Version history ----------------------------------------------------
// v0.1.24: The selection at every scale
// v0.0.14: Session settings dialog, clipboard pane, hex paste, wrapping
// v0.0.11: Initial release

using namespace chrono_compare;

namespace ids = chrono_compare::hex_command_ids;

namespace {

const QByteArray leftBytes = "alpha.beta left.gamma.del.ta.";
const QByteArray rightBytes = "alpha.beta right.gamma.delta.extra line.";

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("missing");
}

// Clicks the button of the next question, when it comes.
void answerQuestion(QMessageBox::StandardButton button)
{
    auto* timer = new QTimer(QApplication::instance());
    QObject::connect(timer, &QTimer::timeout, timer, [timer, button] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            timer->stop();
            timer->deleteLater();
            box->button(button)->click();
        }
    });
    timer->start(5);
}

} // namespace

class TestHexCompare : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void two_files_are_compared_and_the_differences_visited();
    void typing_inserts_and_overwrites_and_is_undone();
    void a_difference_is_copied_to_the_other_side_and_saved();
    void the_clipboard_takes_bytes_as_digits_and_as_text();
    void bytes_are_found_and_replaced_everywhere();
    void only_the_differences_are_shown();
    void closing_saves_what_was_edited_and_the_tab_goes();
    void an_edit_made_while_a_save_runs_is_saved_by_the_next_one();
    void a_missing_file_is_named_and_cannot_be_edited();
    void swapped_sides_keep_their_edits();
    void the_settings_go_through_the_tabs();
    void discarding_a_clipboard_pane_brings_back_what_was_opened();
    void text_that_is_no_hex_is_refused_in_the_hex_column();
    void the_differences_wrap_around_when_the_options_say_so();
    void an_edit_made_while_saving_is_asked_about_before_closing();
    void a_large_file_is_shown_at_its_end();
    void a_selection_covers_exactly_its_bytes_at_every_scale();

private:
    void openFiles(const QString& left, const QString& right);
    void waitCompared() { QTRY_VERIFY(m_view->session().isCompared()); }
    QByteArray bytes(HexSide side) const;
    QString write(const QString& name, const QByteArray& bytes) const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow* m_window = nullptr;
    HexCompareView* m_view = nullptr;
    QString m_left;
    QString m_right;
};

void TestHexCompare::initTestCase()
{
    setUpApplication();
    QApplication::setQuitOnLastWindowClosed(false);
}

QString TestHexCompare::write(const QString& name, const QByteArray& bytes) const
{
    QFile file(m_folder->filePath(name));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? file.fileName() : QString();
}

void TestHexCompare::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_manager = std::make_unique<WindowManager>(m_folder->filePath(QStringLiteral("settings.ini")));
    m_window = m_manager->openWindow();
    m_left = write(QStringLiteral("left.bin"), leftBytes);
    m_right = write(QStringLiteral("right.bin"), rightBytes);
    openFiles(m_left, m_right);
}

void TestHexCompare::cleanup()
{
    m_manager.reset();
}

void TestHexCompare::openFiles(const QString& left, const QString& right)
{
    const SessionRecord record{.type = SessionType::HexCompare, .paths = {left, right}};
    m_view = qobject_cast<HexCompareView*>(
        m_manager->openSession(record, SessionOrigin::Home, m_window->currentView()));
    QVERIFY(m_view != nullptr);
    waitCompared();
}

QByteArray TestHexCompare::bytes(HexSide side) const
{
    const HexContent& content = m_view->session().content(side);
    QByteArray result(content.size(), Qt::Uninitialized);
    content.read(0, result.data(), result.size());
    return result;
}

void TestHexCompare::two_files_are_compared_and_the_differences_visited()
{
    QCOMPARE(m_view->statusTexts().at(0).text, QStringLiteral("Binary differences"));
    QCOMPARE(m_view->statusTexts().at(1).text, QStringLiteral("Insert"));
    m_view->runCommand(ids::nextDifference, false);
    QCOMPARE(m_view->cursor().offset(), 11);
    QCOMPARE(m_view->commandState(ids::byteAddress)->caption, QStringLiteral("Byte Address = 0000000B"));
    while (m_view->messageText().isEmpty()) {
        m_view->runCommand(ids::nextDifference, false);
    }
    QCOMPARE(m_view->messageText(), QStringLiteral("No more differences were found."));
}

void TestHexCompare::typing_inserts_and_overwrites_and_is_undone()
{
    HexPane* pane = m_view->panel(HexSide::Left).pane();
    pane->setFocus();
    QTest::keyClicks(pane, QStringLiteral("4a4B"));
    QCOMPARE(bytes(HexSide::Left), "JK" + leftBytes);
    QVERIFY(m_view->isModified());
    QTest::keyClick(pane, Qt::Key_Insert);
    QTest::keyClicks(pane, QStringLiteral("41"));
    QCOMPARE(bytes(HexSide::Left), "JKA" + leftBytes.sliced(1));
    QTest::keyClick(pane, Qt::Key_Tab);
    QTest::keyClicks(pane, QStringLiteral("xy"));
    QCOMPARE(bytes(HexSide::Left), "JKAxy" + leftBytes.sliced(3));
    QTest::keyClick(pane, Qt::Key_Backspace);
    QTest::keyClick(pane, Qt::Key_Delete);
    QCOMPARE(bytes(HexSide::Left), "JKAx" + leftBytes.sliced(4));
    for (int i = 0; i < 7; ++i) {
        m_view->runCommand(ids::undo, false);
    }
    QCOMPARE(bytes(HexSide::Left), leftBytes);
    QVERIFY(!m_view->isModified());
}

void TestHexCompare::a_difference_is_copied_to_the_other_side_and_saved()
{
    m_view->runCommand(ids::nextDifference, false);
    m_view->runCommand(ids::copyToOtherSide, false);
    QVERIFY(bytes(HexSide::Right).startsWith("alpha.beta left.gamma.del"));
    m_view->runCommand(ids::selectAll, false);
    m_view->runCommand(ids::copyToOtherSide, false);
    QCOMPARE(bytes(HexSide::Right), leftBytes);
    QTRY_COMPARE(m_view->statusTexts().at(0).text, QStringLiteral("Binary same"));
    m_view->cursor().setSide(HexSide::Right);
    m_view->runCommand(ids::saveFile, false);
    QTRY_VERIFY(!m_view->isModified());
    QCOMPARE(readFile(m_right), leftBytes);
    // Undo goes back beyond the save.
    m_view->runCommand(ids::undo, false);
    m_view->runCommand(ids::undo, false);
    QCOMPARE(bytes(HexSide::Right), rightBytes);
    QVERIFY(m_view->isModified());
}

void TestHexCompare::the_clipboard_takes_bytes_as_digits_and_as_text()
{
    m_view->cursor().setOffset(HexSide::Left, 0, 5);
    m_view->runCommand(ids::copy, false);
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("61 6C 70 68 61"));
    m_view->cursor().setOffset(HexSide::Right, 0);
    m_view->runCommand(ids::paste, false);
    QCOMPARE(bytes(HexSide::Right), "alpha" + rightBytes);
    QApplication::clipboard()->setText(QStringLiteral("30 31"));
    m_view->runCommand(ids::paste, false);
    QCOMPARE(bytes(HexSide::Right), "alpha01" + rightBytes);
    m_view->cursor().setOffset(HexSide::Right, 0, 7);
    m_view->runCommand(ids::cut, false);
    QTRY_COMPARE(bytes(HexSide::Right), rightBytes);
}

void TestHexCompare::bytes_are_found_and_replaced_everywhere()
{
    m_view->runCommand(ids::replace, false);
    HexFindPanel& panel = m_view->findPanel();
    panel.findBox()->setEditText(QStringLiteral("TA"));
    QTest::keyClick(panel.findBox()->lineEdit(), Qt::Key_Return);
    QTRY_COMPARE(m_view->cursor().offset(), 10);
    QVERIFY(m_view->cursor().hasSelection());
    panel.replaceBox()->setEditText(QStringLiteral("--"));
    for (QPushButton* button : panel.findChildren<QPushButton*>()) {
        if (button->text() == QLatin1String("Replace A&ll")) {
            button->click();
        }
    }
    QTRY_COMPARE(bytes(HexSide::Left), QByteArray(leftBytes).replace("ta", "--"));
    QCOMPARE(bytes(HexSide::Right), QByteArray(rightBytes).replace("ta", "--"));
}

void TestHexCompare::only_the_differences_are_shown()
{
    QByteArray large(5000, 'a');
    const QString left = write(QStringLiteral("a.bin"), large);
    large[4000] = 'b';
    openFiles(left, write(QStringLiteral("b.bin"), large));
    m_view->runCommand(ids::showDifferences, true);
    QCOMPARE(m_view->session().visible().count(), 33);
    QVERIFY(m_view->commandState(ids::showDifferences)->checked);
    m_view->runCommand(ids::showAll, true);
    QCOMPARE(m_view->session().visible().count(), 5000);
}

void TestHexCompare::closing_saves_what_was_edited_and_the_tab_goes()
{
    m_view->cursor().setOffset(HexSide::Left, 0);
    m_view->cursor().setColumn(HexColumn::Text);
    QVERIFY(m_view->editor().type(QStringLiteral("Z")));
    QTimer::singleShot(0, this, [] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        QVERIFY(box != nullptr);
        box->button(QMessageBox::Save)->click();
    });
    QPointer<HexCompareView> view(m_view);
    m_window->closeView(m_view);
    QTRY_VERIFY(view == nullptr);
    QCOMPARE(readFile(m_left), "Z" + leftBytes);
}

void TestHexCompare::an_edit_made_while_a_save_runs_is_saved_by_the_next_one()
{
    m_view->cursor().setOffset(HexSide::Left, 0);
    m_view->cursor().setColumn(HexColumn::Text);
    QVERIFY(m_view->editor().type(QStringLiteral("Y")));
    m_view->runCommand(ids::saveFile, false);
    QVERIFY(m_view->session().isSaving());
    m_view->runCommand(ids::undo, false);
    m_view->cursor().setOffset(HexSide::Left, 0);
    QVERIFY(m_view->editor().type(QStringLiteral("Z")));
    m_view->runCommand(ids::saveFile, false);
    QTRY_VERIFY(!m_view->isModified() && !m_view->session().isSaving());
    QCOMPARE(readFile(m_left), "Z" + leftBytes);
}

void TestHexCompare::a_missing_file_is_named_and_cannot_be_edited()
{
    openFiles(m_left, m_folder->filePath(QStringLiteral("not-there.bin")));
    QVERIFY(m_view->session().fileState(HexSide::Right) == HexSession::FileState::Failed);
    QVERIFY(!m_view->panel(HexSide::Right).infoText().isEmpty());
    QVERIFY(!m_view->session().canEdit(HexSide::Right));
    QVERIFY(m_view->session().canEdit(HexSide::Left));
}

void TestHexCompare::swapped_sides_keep_their_edits()
{
    m_view->cursor().setOffset(HexSide::Left, 0);
    m_view->cursor().setColumn(HexColumn::Text);
    m_view->editor().type(QStringLiteral("Z"));
    m_view->runCommand(ids::swapSides, false);
    QCOMPARE(bytes(HexSide::Right), "Z" + leftBytes);
    QCOMPARE(m_view->sessionRecord().paths, (QStringList{m_right, m_left}));
    QVERIFY(m_view->session().isModified(HexSide::Right));
    m_view->runCommand(ids::undo, false);
    QCOMPARE(bytes(HexSide::Right), leftBytes);
}

void TestHexCompare::the_settings_go_through_the_tabs()
{
    SessionRecord record = m_view->sessionRecord();
    HexSettings settings = hexSettingsOf(record);
    settings.leftEditingDisabled = true;
    settings.alignment = ByteAlignment::None;
    storeHexSettings(record, settings);
    SessionRecord stored;
    for (SessionSettingsTab* tab : createHexSettingsTabs()) {
        tab->load(record);
        tab->store(stored);
        delete tab;
    }
    QCOMPARE(hexSettingsOf(stored), settings);
    QCOMPARE(stored.paths, record.paths);
    m_view->applyRecord(record);
    waitCompared();
    SessionSettingsDialog dialog(*m_view);
    dialog.accept();
    QCOMPARE(m_view->session().settings(), settings);
    QVERIFY(!m_view->session().canEdit(HexSide::Left));
}

void TestHexCompare::discarding_a_clipboard_pane_brings_back_what_was_opened()
{
    QApplication::clipboard()->setText(QStringLiteral("copied"));
    m_view->cursor().setSide(HexSide::Left);
    m_view->runCommand(ids::openClipboard, false);
    waitCompared();
    QCOMPARE(bytes(HexSide::Left), QByteArray("copied"));
    QVERIFY(!m_view->commandState(ids::compareParents)->enabled);
    m_view->cursor().setColumn(HexColumn::Text);
    m_view->editor().type(QStringLiteral("Z"));
    QVERIFY(m_view->isModified());
    answerQuestion(QMessageBox::Discard);
    m_view->runCommand(ids::reload, false);
    waitCompared();
    QCOMPARE(bytes(HexSide::Left), QByteArray("copied"));
    QVERIFY(!m_view->isModified());
}

void TestHexCompare::text_that_is_no_hex_is_refused_in_the_hex_column()
{
    QApplication::clipboard()->setText(QStringLiteral("hello"));
    m_view->cursor().setOffset(HexSide::Left, 0);
    m_view->runCommand(ids::paste, false);
    QCOMPARE(bytes(HexSide::Left), leftBytes);
    QCOMPARE(m_view->statusTexts().at(2).text, QStringLiteral("The clipboard holds no hex bytes."));
    m_view->cursor().setColumn(HexColumn::Text);
    m_view->runCommand(ids::paste, false);
    QCOMPARE(bytes(HexSide::Left), "hello" + leftBytes);
}

void TestHexCompare::the_differences_wrap_around_when_the_options_say_so()
{
    NextDifferenceOptions options;
    options.wrapAround = true;
    options.save(m_manager->settings());
    m_view->runCommand(ids::previousDifference, false);
    QVERIFY(m_view->cursor().offset() > 11);
    m_view->runCommand(ids::nextDifference, false);
    QCOMPARE(m_view->cursor().offset(), 11);
}

void TestHexCompare::an_edit_made_while_saving_is_asked_about_before_closing()
{
    m_view->cursor().setOffset(HexSide::Left, 0);
    m_view->cursor().setColumn(HexColumn::Text);
    m_view->editor().type(QStringLiteral("Y"));
    QPointer<HexCompareView> view(m_view);
    answerQuestion(QMessageBox::Save);
    m_window->closeView(m_view);
    // The save runs on another thread; its answer comes through the event loop.
    m_view->editor().type(QStringLiteral("Z"));
    answerQuestion(QMessageBox::Save);
    QTRY_VERIFY(view == nullptr);
    QCOMPARE(readFile(m_left), "YZ" + leftBytes);
}

void TestHexCompare::a_large_file_is_shown_at_its_end()
{
    QByteArray large(3 * 1024 * 1024, 'a');
    const QString left = write(QStringLiteral("a.bin"), large);
    large.append("end");
    openFiles(left, write(QStringLiteral("b.bin"), large));
    m_window->show();
    QTest::keyClick(m_view->panel(HexSide::Right).pane(), Qt::Key_End, Qt::ControlModifier);
    QVERIFY(m_view->cursor().topRow() > 0);
    char last = 0;
    QTRY_VERIFY(m_view->session().content(HexSide::Right).tryRead(large.size() - 1, &last, 1));
    QCOMPARE(last, 'd');
}

void TestHexCompare::a_selection_covers_exactly_its_bytes_at_every_scale()
{
    openFiles(write(QStringLiteral("a.bin"), QByteArray(200, 'a')), write(QStringLiteral("b.bin"), QByteArray(200, 'a')));
    m_window->resize(1400, 600);
    QList<HexPane*> panes = m_view->findChildren<HexPane*>();
    QCOMPARE(panes.size(), 2);
    QTRY_VERIFY(panes.first()->width() > 300);
    const auto left = [](const HexPane* one, const HexPane* other) {
        return one->mapToGlobal(QPoint()).x() < other->mapToGlobal(QPoint()).x();
    };
    auto* pane = *std::ranges::min_element(panes, left);
    m_view->cursor().setPlace(HexSide::Left, HexColumn::Text, 3);
    m_view->cursor().setPosition(6, true);
    for (HexPane* each : panes) {
        each->clearFocus(); // no caret over the edge
    }
    const QColor selection = HexColors::forPalette(pane->palette()).selection;
    for (int percent = 75; percent <= 150; percent += 5) {
        setProgramScale(percent);
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
        const HexMetrics metrics(HexViewOptions(), 200, m_view->cursor().rowLength());
        const QImage picture = pane->viewport()->grab().toImage();
        // The topmost line of a row has no letters in it.
        for (int x = metrics.textX(0); x < metrics.textX(7); ++x) {
            const bool inside = x >= metrics.textX(3) && x < metrics.textX(6);
            QVERIFY2((picture.pixelColor(x, 0) == selection) == inside,
                     qPrintable(QStringLiteral("%1%, x %2 of %3 to %4, %5 not %6, scrolled %7, %8 bytes")
                                    .arg(percent)
                                    .arg(x)
                                    .arg(metrics.textX(3))
                                    .arg(metrics.textX(6))
                                    .arg(picture.pixelColor(x, 0).name(), selection.name())
                                    .arg(pane->horizontalScrollBar()->value())
                                    .arg(m_view->cursor().rowLength())));
        }
    }
    setProgramScale(100);
}

QTEST_MAIN(TestHexCompare)
#include "test_hex_compare.moc"
