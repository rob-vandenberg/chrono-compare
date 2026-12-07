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
#include "settings/theme.h"
#include "text/text_pane.h"
#include "textcompare/text_compare_command_ids.h"
#include "textedit/find_in_files_dialog.h"
#include "textedit/text_edit_command_ids.h"
#include "textedit/text_edit_view.h"
#include "textpatch/text_patch_view.h"

#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_text_edit_and_patch.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

using namespace chrono_compare;
namespace ids = text_command_ids;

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

bool answer(QMessageBox::StandardButton button)
{
    QMessageBox* box = nullptr;
    return QTest::qWaitFor(
               [&box] {
                   for (QWidget* widget : QApplication::topLevelWidgets()) {
                       if (auto* found = qobject_cast<QMessageBox*>(widget); found != nullptr && found->isVisible()) {
                           box = found;
                       }
                   }
                   return box != nullptr;
               },
               patience)
        && (box->button(button)->click(), true);
}

const QByteArray twoFilePatch = "--- left/a.cpp\n+++ right/a.cpp\n@@ -10,3 +10,4 @@\n same // c\n-old one\n+new one\n+more\n"
                                " end\n@@ -40,2 +41,2 @@\n x\n-y\n+z\n--- left/b.txt\n+++ right/b.txt\n@@ -1 +1 @@\n-1\n+2\n";

} // namespace

class TestTextEditAndPatch : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;

    QString path(const char* name) const { return m_folder->filePath(QString::fromLatin1(name)); }

    template <typename View>
    View* open(SessionType type, const QString& file)
    {
        SessionRecord record;
        record.type = type;
        if (!file.isEmpty()) {
            record.paths = {file};
        }
        return qobject_cast<View*>(m_manager->openSession(record, SessionOrigin::New, nullptr));
    }

    TextEditView* edit(const QString& file)
    {
        auto* view = open<TextEditView>(SessionType::TextEdit, file);
        if (!QTest::qWaitFor([view] { return view->file().state() == TextFileSide::State::Ready; }, patience)) {
            QTest::qFail("not read", __FILE__, __LINE__);
        }
        return view;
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

    void aFileIsEditedAndSaved()
    {
        writeFile(path("a.cpp"), "int a; // one\r\nint b;\r\n");
        TextEditView* view = edit(path("a.cpp"));
        QVERIFY(QTest::qWaitFor(
            [view] { return view->pane().syntaxSource()->elementName(0, 8) == QLatin1String("Comment"); }, patience));
        view->pane().setCaret({1, 0});
        view->pane().typeText(QStringLiteral("x"));
        QVERIFY(view->commandState(ids::undo)->enabled);
        view->runCommand(ids::saveFile, false);
        QVERIFY(QTest::qWaitFor([view] { return !view->isModified(); }, patience));
        QCOMPARE(readFile(path("a.cpp")), QByteArray("int a; // one\r\nxint b;\r\n"));
        // A comment that is opened reaches the lines far below it.
        view->pane().setCaret({0, 0});
        view->pane().typeText(QStringLiteral("/*"));
        QVERIFY(QTest::qWaitFor(
            [view] { return view->pane().syntaxSource()->elementName(1, 2) == QLatin1String("Comment"); }, patience));
    }

    void closingAsks()
    {
        writeFile(path("a.txt"), "a\n");
        TextEditView* view = edit(path("a.txt"));
        view->pane().typeText(QStringLiteral("x"));
        QTimer::singleShot(0, this, [] { answer(QMessageBox::Save); });
        const QPointer<TextEditView> gone(view);
        m_manager->windowOf(view)->closeView(view);
        QVERIFY(QTest::qWaitFor([gone] { return gone.isNull(); }, patience));
        QCOMPARE(readFile(path("a.txt")), QByteArray("xa\n"));
    }

    void foundLinesAreOpened()
    {
        writeFile(path("a.txt"), "a\n");
        writeFile(path("b.txt"), "one\ntwo needle\n");
        TextEditView* view = edit(path("a.txt"));
        view->runCommand(edit_command_ids::findInFiles, false);
        auto* dialog = view->findChild<FindInFilesDialog*>();
        QVERIFY(dialog != nullptr);
        dialog->prepare(QStringLiteral("needle"), m_folder->path());
        dialog->startOrStop();
        QVERIFY(QTest::qWaitFor([dialog] { return dialog->results()->topLevelItemCount() == 1; }, patience));
        emit dialog->results()->itemActivated(dialog->results()->topLevelItem(0), 0);
        auto* other = qobject_cast<TextEditView*>(m_manager->windowOf(view)->currentView());
        QVERIFY(other != nullptr && other != view);
        QVERIFY(QTest::qWaitFor([other] { return other->pane().caret() == TextPosition{1, 4}; }, patience));
    }

    void aPatchIsShown()
    {
        writeFile(path("a.patch"), twoFilePatch);
        auto* view = open<TextPatchView>(SessionType::TextPatch, path("a.patch"));
        QVERIFY(QTest::qWaitFor([view] { return view->isShown(); }, patience));
        QCOMPARE(view->files().size(), 2);
        // The pieces with what is left out before them, and the ends.
        QCOMPARE(view->pane(0).rows().row(0).hidden, 9);
        QCOMPARE(view->pane(1).rows().row(5).hidden, 27);
        QCOMPARE(view->pane(1).rows().shownNumber(4), 41);
        QVERIFY(view->pane(0).isReadOnly());
        view->runCommand(ids::nextSection, false);
        QCOMPARE(view->pane(0).caretRow(), 2);
        view->runCommand(ids::nextSection, false);
        QCOMPARE(view->pane(0).caretRow(), 7);
        view->runCommand(ids::nextFiles, false);
        QVERIFY(QTest::qWaitFor([view] { return view->pane(1).document().line(0) == QLatin1String("2"); }, patience));
        QVERIFY(!view->commandState(ids::nextFiles)->enabled);
    }

    void aFileThatIsNoPatchIsTold()
    {
        writeFile(path("a.patch"), "no patch\n");
        auto* view = open<TextPatchView>(SessionType::TextPatch, path("a.patch"));
        QVERIFY(QTest::qWaitFor(
            [view] {
                for (const QLabel* label : view->findChildren<QLabel*>()) {
                    if (label->text().contains(QLatin1String("no patch that can be shown"))) {
                        return true;
                    }
                }
                return false;
            },
            patience));
    }

    void screenshots()
    {
        const QString target = qEnvironmentVariable("CHRONO_COMPARE_SCREENSHOTS");
        if (target.isEmpty()) {
            QSKIP("only when pictures are wanted");
        }
        writeFile(path("a.patch"), twoFilePatch);
        writeFile(path("a.cpp"), "int a; // one\nint needle;\n");
        for (const bool dark : {false, true}) {
            QApplication::setPalette(dark ? darkPalette() : lightPalette());
            const QString name = dark ? QStringLiteral("dark") : QStringLiteral("light");
            auto* patch = open<TextPatchView>(SessionType::TextPatch, path("a.patch"));
            QVERIFY(QTest::qWaitFor([patch] { return patch->isShown(); }, patience));
            patch->runCommand(ids::lineNumbers, true);
            MainWindow* window = m_manager->windowOf(patch);
            window->resize(1100, 420);
            QTest::qWait(100);
            QVERIFY(window->grab().save(target + QStringLiteral("/patch-%1.png").arg(name)));
            TextEditView* view = edit(path("a.cpp"));
            QTest::qWait(150);
            QVERIFY(window->grab().save(target + QStringLiteral("/edit-%1.png").arg(name)));
            view->runCommand(edit_command_ids::findInFiles, false);
            auto* dialog = view->findChild<FindInFilesDialog*>();
            dialog->prepare(QStringLiteral("needle"), m_folder->path());
            dialog->startOrStop();
            QVERIFY(QTest::qWaitFor([dialog] { return dialog->results()->topLevelItemCount() > 0; }, patience));
            QTest::qWait(50);
            QVERIFY(dialog->grab().save(target + QStringLiteral("/find-in-files-%1.png").arg(name)));
        }
    }
};

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    chrono_compare::setUpApplication();
    QCoreApplication::setApplicationName(QStringLiteral("chrono-compare-test"));
    TestTextEditAndPatch test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_text_edit_and_patch.moc"
