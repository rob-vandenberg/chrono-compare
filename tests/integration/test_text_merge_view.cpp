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
#include "sessions/session_settings_dialog.h"
#include "settings/theme.h"
#include "textcompare/text_compare_command_ids.h"
#include "textmerge/text_merge_command_ids.h"
#include "textmerge/text_merge_view.h"
#include "files/file_stamp.h"
#include "textcompare/text_file_side.h"

#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_text_merge_view.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

using namespace chrono_compare;
namespace ids = text_command_ids;
namespace own = merge_command_ids;

namespace {

constexpr int patience = 8000;

void writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool answer(const QString& buttonText)
{
    QMessageBox* box = nullptr;
    if (!QTest::qWaitFor(
            [&box] {
                for (QWidget* widget : QApplication::topLevelWidgets()) {
                    if (auto* found = qobject_cast<QMessageBox*>(widget); found != nullptr && found->isVisible()) {
                        box = found;
                    }
                }
                return box != nullptr;
            },
            patience)) {
        return false;
    }
    for (QAbstractButton* button : box->buttons()) {
        if (button->text().remove(QLatin1Char('&')) == buttonText) {
            button->click();
            return true;
        }
    }
    return false;
}

} // namespace

class TestTextMergeView : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;

    QString path(const char* name) const { return m_folder->filePath(QString::fromLatin1(name)); }

    TextMergeView* open(const QByteArray& left, const QByteArray& center, const QByteArray& right,
                        const QString& output = {})
    {
        writeFile(path("left.txt"), left);
        writeFile(path("right.txt"), right);
        SessionRecord record;
        record.type = SessionType::TextMerge;
        record.paths = {path("left.txt"), path("right.txt"), QString(), output};
        if (!center.isEmpty()) {
            writeFile(path("center.txt"), center);
            record.paths[2] = path("center.txt");
        }
        auto* view = qobject_cast<TextMergeView*>(m_manager->openSession(record, SessionOrigin::New, nullptr));
        wait(view);
        return view;
    }

    static void wait(TextMergeView* view)
    {
        QVERIFY(QTest::qWaitFor([view] { return view->isMerged(); }, patience));
    }

    static QString output(const TextMergeView* view)
    {
        const TextDocument& document = view->file(MergeOutputSide).document();
        return document.text({{0, 0}, document.end()});
    }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        m_manager = std::make_unique<WindowManager>(path("settings.ini"));
    }

    void cleanup()
    {
        m_manager.reset();
        m_folder.reset();
    }

    void conflictsAreGoneThroughTakenAndSaved()
    {
        const QString target = path("out.txt");
        writeFile(target, "what was there before\n");
        TextMergeView* view = open("1\nL\n3\n4\n5\n6\n", "1\n2\n3\n4\n5\n6\n", "1\nR\n3\n4\n5\n6\n7\n", target);
        QCOMPARE(output(view), QStringLiteral("1\n2\n3\n4\n5\n6\n7\n"));
        QCOMPARE(view->statusTexts().first().text, QStringLiteral("1 conflict section(s)"));
        QVERIFY(view->pane(MergeLeft).isReadOnly());
        view->runCommand(own::nextConflict, false);
        QCOMPARE(view->pane(MergeOutputSide).caretRow(), 1);

        // A conflict that is left is asked about, and nothing is written before the person says so.
        view->runCommand(ids::saveFile, false);
        QVERIFY(answer(QStringLiteral("Cancel")));
        QCOMPARE(readFile(target), QByteArray("what was there before\n"));
        view->runCommand(own::takeRight, false);
        QCOMPARE(output(view), QStringLiteral("1\nR\n3\n4\n5\n6\n7\n"));
        QCOMPARE(view->statusTexts().first().text, QStringLiteral("0 conflict section(s)"));
        view->runCommand(ids::undo, false);
        QCOMPARE(view->statusTexts().first().text, QStringLiteral("1 conflict section(s)"));
        view->runCommand(own::takeLeftRight, false);
        view->runCommand(ids::saveFile, false);
        QVERIFY(QTest::qWaitFor([view] { return !view->isModified(); }, patience));
        QCOMPARE(readFile(target), QByteArray("1\nL\nR\n3\n4\n5\n6\n7\n"));
        QCOMPARE(readFile(path("left.txt")), QByteArray("1\nL\n3\n4\n5\n6\n"));
    }

    void theOutputIsTypedIn()
    {
        TextMergeView* view = open("a\nL\nc\n", "a\nb\nc\n", "a\nR\nc\n");
        view->pane(MergeOutputSide).setCaret({1, 0});
        view->pane(MergeOutputSide).typeText(QStringLiteral("own "));
        QCOMPARE(output(view), QStringLiteral("a\nown b\nc\n"));
        QCOMPARE(view->output().sourceOfLine(1), MergeSource::Edited);
        view->runCommand(own::conflict, true);
        QVERIFY(!view->output().merge().hasConflicts());
        view->pane(MergeOutputSide).setCaret({0, 0});
        view->runCommand(ids::nextEdit, false);
        QCOMPARE(view->pane(MergeOutputSide).caretRow(), 1);
        QVERIFY(view->isModified());
    }

    void withoutACenterTheOutputCanGoToASide()
    {
        TextMergeView* view = open("alpha\nbeta left\n", {}, "alpha\nbeta right\nextra\n");
        QCOMPARE(output(view), QStringLiteral("alpha\nbeta left\nextra\n"));
        QVERIFY(!view->commandState(own::takeCenter)->enabled);
        QVERIFY(!view->isModified());
        auto* panel = view->findChild<MergeOutputPanel*>();
        emit panel->targetChosen(MergeOutputPanel::Target::Right, {});
        QCOMPARE(view->outputPath(), path("right.txt"));
        QVERIFY(view->isModified());
        view->runCommand(own::nextConflict, false);
        view->runCommand(own::takeRight, false);
        // The side was changed by another program since it was read: that is asked, not overwritten.
        writeFile(path("right.txt"), "someone else's\n");
        view->runCommand(ids::saveFile, false);
        QVERIFY(answer(QStringLiteral("Cancel")));
        QCOMPARE(readFile(path("right.txt")), QByteArray("someone else's\n"));
    }

    void savingOverAnInputIsNoChangeByAnotherProgram()
    {
        TextMergeView* view = open("alpha\nbeta left\n", {}, "alpha\nbeta right\n");
        emit view->findChild<MergeOutputPanel*>()->targetChosen(MergeOutputPanel::Target::Left, {});
        view->runCommand(own::nextConflict, false);
        view->runCommand(own::takeRight, false);
        view->runCommand(ids::saveFile, false);
        QVERIFY(QTest::qWaitFor([view] { return !view->isModified(); }, patience));
        QCOMPARE(readFile(path("left.txt")), QByteArray("alpha\nbeta right\n"));
        for (const TextFileSide* side : view->findChildren<TextFileSide*>()) {
            if (side->path() == path("left.txt")) {
                QVERIFY(side->stamp() == fileStamp(path("left.txt")).value());
            }
        }
    }

    void mergingAgainAsks()
    {
        TextMergeView* view = open("a\nL\nc\n", "a\nb\nc\n", "a\nR\nc\n");
        view->runCommand(own::nextConflict, false);
        view->runCommand(own::takeLeft, false);
        view->runCommand(ids::swapSides, false);
        QVERIFY(answer(QStringLiteral("Cancel")));
        QCOMPARE(output(view), QStringLiteral("a\nL\nc\n"));
        view->runCommand(ids::swapSides, false);
        QVERIFY(answer(QStringLiteral("Discard")));
        wait(view);
        QCOMPARE(output(view), QStringLiteral("a\nb\nc\n"));
        QCOMPARE(view->file(MergeLeft).path(), path("right.txt"));
    }

    void closingAsksForTheOutput()
    {
        TextMergeView* view = open("a\nb\nL\n", "a\nb\n", "a\nb\n", path("out.txt"));
        QTimer::singleShot(0, this, [] { answer(QStringLiteral("Save")); });
        const QPointer<TextMergeView> gone(view);
        m_manager->windowOf(view)->closeView(view);
        QVERIFY(QTest::qWaitFor([gone] { return gone.isNull(); }, patience));
        QCOMPARE(readFile(path("out.txt")), QByteArray("a\nb\nL\n"));
    }

    void theOutputStandsInAWindowOfItsOwn()
    {
        TextMergeView* view = open("a\n", "a\n", "a\n");
        view->runCommand(own::detached, true);
        auto* panel = view->findChild<MergeOutputPanel*>();
        QVERIFY(panel != nullptr && panel->isWindow());
        panel->close();
        QVERIFY(!view->commandState(own::detached)->checked);
        QVERIFY(view->isAncestorOf(&view->pane(MergeOutputSide)));
    }

    void pathsOfTheRecordStayInTheirOrder()
    {
        TextMergeView* view = open("a\n", "b\n", "c\n", path("out.txt"));
        QCOMPARE(view->sessionRecord().paths,
                 (QStringList{path("left.txt"), path("right.txt"), path("center.txt"), path("out.txt")}));
        QCOMPARE(view->file(MergeCenter).path(), path("center.txt"));
        QVERIFY(!view->isSessionChanged());
    }

    void screenshots()
    {
        const QString target = qEnvironmentVariable("CHRONO_COMPARE_SCREENSHOTS");
        if (target.isEmpty()) {
            QSKIP("only when pictures are wanted");
        }
        for (const bool dark : {false, true}) {
            QApplication::setPalette(dark ? darkPalette() : lightPalette());
            const QString name = dark ? QStringLiteral("dark") : QStringLiteral("light");
            TextMergeView* view = open("1\nleft two\n3\n4\nleft five\n6\n7\nsame\n9\n10\n",
                                       "1\ntwo\n3\n4\nfive\n6\n7\n8\n9\n10\n",
                                       "1\nright two\n3\n4\nfive\n6\n7\nsame\n9\n10\nright end\n");
            MainWindow* window = m_manager->windowOf(view);
            window->resize(1250, 760);
            QTest::qWait(100);
            view->runCommand(own::nextConflict, false);
            view->pane(MergeOutputSide).setCaret({8, 0});
            view->pane(MergeOutputSide).typeText(QStringLiteral("typed "));
            QTest::qWait(150);
            QVERIFY(window->grab().save(target + QStringLiteral("/merge-%1.png").arg(name)));
            TextMergeView* two = open("alpha\nbeta left\ngamma\n", {}, "alpha\nbeta right\ngamma\nextra line\n");
            two->runCommand(own::showChanges, true);
            QTest::qWait(150);
            QVERIFY(window->grab().save(target + QStringLiteral("/merge-two-%1.png").arg(name)));
            two->runCommand(ids::showAll, true);
            SessionSettingsDialog dialog(*view);
            dialog.show();
            auto* tabs = dialog.findChild<QTabWidget*>();
            for (const int tab : {0, 1, 3}) {
                tabs->setCurrentIndex(tab);
                QTest::qWait(30);
                QVERIFY(dialog.grab().save(target + QStringLiteral("/merge-tab%1-%2.png").arg(tab).arg(name)));
            }
            dialog.reject();
        }
    }
};

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    chrono_compare::setUpApplication();
    QCoreApplication::setApplicationName(QStringLiteral("chrono-compare-test"));
    TestTextMergeView test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_text_merge_view.moc"
