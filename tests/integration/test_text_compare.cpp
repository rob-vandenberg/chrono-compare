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
#include "formats/file_format_library.h"
#include "frame/command_ids.h"
#include "frame/main_window.h"
#include "frame/session_view_registry.h"
#include "frame/window_manager.h"
#include "sessions/program.h"
#include "sessions/session_settings_dialog.h"
#include "settings/settings_window.h"
#include "settings/theme.h"
#include "textcompare/format_choice.h"
#include "textcompare/text_compare_command_ids.h"
#include "textcompare/text_compare_view.h"
#include "textcompare/text_replacement_dialog.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// test_text_compare.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Enter in the box of a clipboard pane
// v0.0.16: Cancel keeps the old settings
// v0.0.12: Initial release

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

// The answer to the message box that is open, or comes.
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

class TestTextCompare : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WindowManager> m_manager;
    QString m_left;
    QString m_right;

    TextCompareView* open(const QByteArray& left, const QByteArray& right, const QString& ending = QStringLiteral("txt"))
    {
        m_left = m_folder->filePath(QStringLiteral("left.") + ending);
        m_right = m_folder->filePath(QStringLiteral("right.") + ending);
        writeFile(m_left, left);
        writeFile(m_right, right);
        SessionRecord record;
        record.type = SessionType::TextCompare;
        record.paths = {m_left, m_right};
        auto* view = qobject_cast<TextCompareView*>(m_manager->openSession(record, SessionOrigin::New, nullptr));
        wait(view);
        return view;
    }

    static void wait(TextCompareView* view)
    {
        QVERIFY(QTest::qWaitFor([view] { return view->runner().isCurrent(); }, patience));
    }

    static QString text(const TextCompareView* view, int side)
    {
        const TextDocument& document = view->side(side).document();
        return document.text({{0, 0}, document.end()});
    }

    static DifferenceKind kind(const TextCompareView* view, int row)
    {
        return view->runner().comparison()->rows()[size_t(row)].kind;
    }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        m_manager = std::make_unique<WindowManager>(m_folder->filePath(QStringLiteral("settings.ini")));
    }

    void cleanup()
    {
        m_manager.reset();
        m_folder.reset();
    }

    void differencesAreShownAndGoneThrough()
    {
        TextCompareView* view = open("a\nb\nc\nd\ne\n", "a\nX\nc\nd\nY\n");
        QCOMPARE(view->statusTexts().first().text, QStringLiteral("2 difference section(s)"));
        view->runCommand(ids::nextSection, false);
        QCOMPARE(view->pane(0).caretRow(), 1);
        view->runCommand(ids::nextSection, false);
        QCOMPARE(view->pane(0).caretRow(), 4);
        // No more: the caret stays.
        view->runCommand(ids::nextSection, false);
        QCOMPARE(view->pane(0).caretRow(), 4);
        view->runCommand(ids::previousSection, false);
        QCOMPARE(view->pane(0).caretRow(), 1);

        view->runCommand(ids::showDifferences, true);
        // Two differences, what is hidden between them, and the ends of the files.
        QCOMPARE(view->pane(0).rows().rowCount(), 5);
        QVERIFY(view->commandState(ids::showContext)->enabled);
        view->runCommand(ids::showAll, true);
        QCOMPARE(view->pane(0).rows().rowCount(), 6);
    }

    void differencesWithinALineAreGoneThrough()
    {
        TextCompareView* view = open("same\none two three\n", "same\none 2 3\n");
        view->runCommand(ids::nextDifference, false);
        QCOMPARE(view->pane(0).caret(), (TextPosition{1, 4}));
        view->runCommand(ids::nextDifference, false);
        QCOMPARE(view->pane(0).caret(), (TextPosition{1, 8}));
        view->runCommand(ids::previousDifference, false);
        QCOMPARE(view->pane(0).caret(), (TextPosition{1, 4}));
    }

    void typingIsComparedAtOnce()
    {
        TextCompareView* view = open("a\nb\n", "a\nbc\n");
        view->pane(0).setCaret({1, 1});
        view->pane(0).typeText(QStringLiteral("c"));
        wait(view);
        QCOMPARE(kind(view, 1), DifferenceKind::Same);
        QVERIFY(view->isModified());
        view->runCommand(ids::undo, false);
        wait(view);
        QCOMPARE(kind(view, 1), DifferenceKind::Important);
        QVERIFY(!view->isModified());
    }

    void aSectionAndALineAreCopied()
    {
        TextCompareView* view = open("a\n1\n2\nb\n", "a\nX\nY\nb\n");
        view->pane(0).setCaret({1, 0});
        view->runCommand(ids::copyLineToSide, false);
        wait(view);
        QCOMPARE(text(view, 1), QStringLiteral("a\n1\nY\nb\n"));
        view->runCommand(ids::undo, false);
        // That undid nothing on the left; the right is undone in its own pane.
        view->pane(1).undo();
        wait(view);
        view->pane(0).setCaret({1, 0});
        view->runCommand(ids::copyToSide, false);
        wait(view);
        QCOMPARE(text(view, 1), QStringLiteral("a\n1\n2\nb\n"));
        QCOMPARE(view->statusTexts().first().text, QStringLiteral("0 difference section(s)"));
    }

    void savingKeepsEncodingAndLineEndings()
    {
        TextCompareView* view = open("caf\xe9\r\nb\r\n", "caf\xe9\r\nX\r\n");
        view->pane(0).setCaret({1, 0});
        view->runCommand(ids::copyToSide, false);
        wait(view);
        view->runCommand(ids::copyToSide, false);
        view->pane(1).setFocus();
        emit view->pane(1).activated();
        QVERIFY(view->commandState(ids::saveFile)->enabled);
        view->runCommand(ids::saveFile, false);
        QVERIFY(QTest::qWaitFor([view] { return !view->isModified(); }, patience));
        QCOMPARE(readFile(m_right), QByteArray("caf\xe9\r\nb\r\n"));
    }

    void charactersTheEncodingCannotHoldAreAsked()
    {
        TextCompareView* view = open("caf\xe9\n", "caf\xe9\n");
        view->pane(0).setCaret({0, 0});
        view->pane(0).typeText(QStringLiteral("€中"));
        view->runCommand(ids::saveFile, false);
        QVERIFY(answer(QStringLiteral("Cancel")));
        QCOMPARE(readFile(m_left), QByteArray("caf\xe9\n"));
        QVERIFY(view->isModified());
        view->runCommand(ids::saveFile, false);
        QVERIFY(answer(QStringLiteral("Save as UTF-8")));
        QVERIFY(QTest::qWaitFor([view] { return !view->isModified(); }, patience));
        QCOMPARE(QString::fromUtf8(readFile(m_left)), QStringLiteral("€中café\n"));
    }

    void aFileChangedByAnotherProgramIsAskedAbout()
    {
        TextCompareView* view = open("a\n", "b\n");
        writeFile(m_left, "changed\n");
        view->side(0).checkDisk();
        QVERIFY(answer(QStringLiteral("Yes")));
        QVERIFY(QTest::qWaitFor([view] { return text(view, 0) == QLatin1String("changed\n"); }, patience));
        wait(view);

        // Not read again: saving asks before it replaces what the other program wrote.
        view->pane(0).typeText(QStringLiteral("mine "));
        writeFile(m_left, "changed once more\n");
        view->runCommand(ids::saveFile, false);
        QVERIFY(answer(QStringLiteral("Cancel")));
        QCOMPARE(readFile(m_left), QByteArray("changed once more\n"));
        view->runCommand(ids::saveFile, false);
        QVERIFY(answer(QStringLiteral("Replace")));
        QVERIFY(QTest::qWaitFor([view] { return !view->isModified(); }, patience));
        QVERIFY(readFile(m_left).startsWith("mine "));
    }

    void aReadOnlyFileIsAskedAbout()
    {
        if (::geteuid() == 0) {
            QSKIP("root may write everything");
        }
        TextCompareView* view = open("a\n", "b\n");
        ::chmod(QFile::encodeName(m_left).constData(), 0444);
        view->pane(0).typeText(QStringLiteral("x"));
        view->runCommand(ids::saveFile, false);
        QVERIFY(answer(QStringLiteral("Replace")));
        QVERIFY(QTest::qWaitFor([view] { return !view->isModified(); }, patience));
        QCOMPARE(readFile(m_left), QByteArray("xa\n"));
    }

    void closingAsksAndSaves()
    {
        TextCompareView* view = open("a\n", "b\n");
        view->pane(0).typeText(QStringLiteral("x"));
        MainWindow* window = m_manager->windowOf(view);
        QTimer::singleShot(0, this, [] { answer(QStringLiteral("Cancel")); });
        window->closeView(view);
        QVERIFY(window->views().contains(view));
        QCOMPARE(readFile(m_left), QByteArray("a\n"));
        QTimer::singleShot(0, this, [] { answer(QStringLiteral("Save")); });
        const QPointer<TextCompareView> gone(view);
        window->closeView(view);
        QVERIFY(QTest::qWaitFor([gone] { return gone.isNull(); }, patience));
        QCOMPARE(readFile(m_left), QByteArray("xa\n"));
    }

    void closingDuringASaveSavesAndCloses()
    {
        TextCompareView* view = open("a\n", "b\n");
        view->pane(0).typeText(QStringLiteral("x"));
        view->runCommand(ids::saveFile, false);
        QVERIFY(view->side(0).isSaving());
        QTimer::singleShot(0, this, [] { answer(QStringLiteral("Save")); });
        const QPointer<TextCompareView> gone(view);
        m_manager->windowOf(view)->closeView(view);
        QVERIFY(QTest::qWaitFor([gone] { return gone.isNull(); }, patience));
        QCOMPARE(readFile(m_left), QByteArray("xa\n"));
    }

    void aMissingFileIsMadeByCopying()
    {
        writeFile(m_folder->filePath(QStringLiteral("only.txt")), "a\nb\n");
        SessionRecord record;
        record.type = SessionType::TextCompare;
        record.paths = {m_folder->filePath(QStringLiteral("only.txt")), m_folder->filePath(QStringLiteral("new.txt"))};
        auto* view = qobject_cast<TextCompareView*>(m_manager->openSession(record, SessionOrigin::New, nullptr));
        wait(view);
        view->runCommand(ids::copyToSide, false);
        wait(view);
        emit view->pane(1).activated();
        view->runCommand(ids::saveFile, false);
        QVERIFY(QTest::qWaitFor([view] { return !view->isModified(); }, patience));
        QCOMPARE(readFile(record.paths.at(1)), QByteArray("a\nb\n"));
    }

    void anUnreadableFileIsTold()
    {
        SessionRecord record;
        record.type = SessionType::TextCompare;
        writeFile(m_folder->filePath(QStringLiteral("a.txt")), "a\n");
        record.paths = {m_folder->path(), m_folder->filePath(QStringLiteral("a.txt"))};
        auto* view = qobject_cast<TextCompareView*>(m_manager->openSession(record, SessionOrigin::New, nullptr));
        QVERIFY(QTest::qWaitFor([view] { return view->side(0).state() == TextFileSide::State::Failed; }, patience));
        QVERIFY(view->pane(0).isReadOnly());
        bool told = false;
        for (const QLabel* label : view->pane(0).findChildren<QLabel*>()) {
            told = told || label->text().contains(m_folder->path());
        }
        QVERIFY(told);
    }

    void alignmentAndIgnoredLinesAreForced()
    {
        TextCompareView* view = open("a\nb\nc\n", "a\nX\nY\n");
        view->pane(0).setCaret({1, 0});
        view->runCommand(ids::alignWith, true);
        QVERIFY(view->commandState(ids::alignWith)->checked);
        TextPane& right = view->pane(1);
        right.setCaret({2, 0});
        const QPoint place = right.caretRectangle().center();
        QTest::mouseClick(right.viewport(), Qt::LeftButton, {}, place);
        wait(view);
        const int row = view->runner().comparison()->rowOfLine(CompareSide::Left, 1);
        QCOMPARE(view->runner().comparison()->rows()[size_t(row)].right, 2);

        view->pane(0).setCaret({1, 0});
        emit view->pane(0).activated();
        view->runCommand(ids::ignored, true);
        wait(view);
        QCOMPARE(view->statusTexts().first().text, QStringLiteral("0 difference section(s)"));
        QVERIFY(view->commandState(ids::ignored)->checked);
        view->runCommand(ids::ignored, false);
        wait(view);
        QVERIFY(view->statusTexts().first().text != QStringLiteral("0 difference section(s)"));
    }

    void aReplacementIsMadeFromADifference()
    {
        TextCompareView* view = open("old name\n", "new name\n");
        view->runCommand(ids::replacement, false);
        auto* dialog = view->findChild<TextReplacementDialog*>();
        QVERIFY(dialog != nullptr);
        QCOMPARE(dialog->replacement().find, QStringLiteral("old"));
        QCOMPARE(dialog->replacement().replaceWith, QStringLiteral("new"));
        dialog->accept();
        wait(view);
        QCOMPARE(kind(view, 0), DifferenceKind::Unimportant);
        QVERIFY(view->isSessionChanged());
    }

    void aWrongExpressionIsTold()
    {
        TextReplacement replacement;
        replacement.find = QStringLiteral("(open");
        replacement.regularExpression = true;
        TextReplacementDialog dialog(replacement);
        dialog.show();
        dialog.accept();
        QVERIFY(dialog.isVisible());
        dialog.reject();
    }

    void sidesAreSwapped()
    {
        TextCompareView* view = open("a\n", "b\n");
        view->pane(0).typeText(QStringLiteral("x"));
        view->runCommand(ids::swapSides, false);
        wait(view);
        QCOMPARE(text(view, 1), QStringLiteral("xa\n"));
        QCOMPARE(view->side(1).path(), m_left);
        QVERIFY(view->side(1).isModified());
        QVERIFY(!view->side(0).isModified());
        view->pane(1).undo();
        QCOMPARE(text(view, 1), QStringLiteral("a\n"));
    }

    void settingsAreTakenOver()
    {
        TextCompareView* view = open("a B\n", "a b\n");
        QCOMPARE(kind(view, 0), DifferenceKind::Unimportant);
        SessionSettingsDialog dialog(*view);
        SessionRecord record = view->sessionRecord();
        dialog.editor()->store(record);
        QVERIFY(!TextSessionSettings::fromMap(record.settings).characterCase);
        TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
        settings.characterCase = true;
        settings.store(record.settings);
        dialog.editor()->load(record);
        dialog.accept();
        wait(view);
        QCOMPARE(kind(view, 0), DifferenceKind::Important);
        QVERIFY(TextSessionSettings::fromMap(view->sessionRecord().settings).characterCase);
    }

    void cancelKeepsTheOldEncoding()
    {
        TextCompareView* view = open("a\n", "b\n");
        view->pane(0).typeText(QStringLiteral("x"));
        SessionRecord record = view->sessionRecord();
        TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
        settings.sides[0].encoding = QStringLiteral("UTF-16LE");
        settings.store(record.settings);
        view->applyRecord(record);
        QVERIFY(answer(QStringLiteral("Cancel")));
        QVERIFY(TextSessionSettings::fromMap(view->sessionRecord().settings).sides[0].encoding.isEmpty());
        QCOMPARE(text(view, 0), QStringLiteral("xa\n"));
        view->applyRecord(record);
        QVERIFY(answer(QStringLiteral("Discard")));
        wait(view);
        QCOMPARE(view->side(0).encoding().name, QStringLiteral("UTF-16LE"));
    }

    void theClipboardIsCompared()
    {
        TextCompareView* view = open("a\n", "b\n");
        QGuiApplication::clipboard()->setText(QStringLiteral("from the clipboard"));
        view->runCommand(ids::openClipboard, false);
        wait(view);
        QCOMPARE(text(view, 0), QStringLiteral("from the clipboard"));
        QCOMPARE(view->side(0).caption(), QStringLiteral("Clipboard"));
        QCOMPARE(readFile(m_left), QByteArray("a\n"));
    }

    void enterInTheBoxOfAClipboardPaneKeepsIt()
    {
        TextCompareView* view = open("a\n", "b\n");
        QGuiApplication::clipboard()->setText(QStringLiteral("from the clipboard"));
        view->runCommand(ids::openClipboard, false);
        wait(view);
        QComboBox* box = nullptr;
        for (QComboBox* candidate : view->findChildren<QComboBox*>()) {
            if (candidate->isEditable() && candidate->currentText() == QStringLiteral("Clipboard")) {
                box = candidate;
            }
        }
        QVERIFY(box != nullptr);
        QTest::keyClick(box->lineEdit(), Qt::Key_Return);
        wait(view);
        QCOMPARE(text(view, 0), QStringLiteral("from the clipboard"));
        // A path typed there still opens.
        box->setEditText(m_right);
        QTest::keyClick(box->lineEdit(), Qt::Key_Return);
        wait(view);
        QCOMPARE(view->side(0).path(), m_right);
        QCOMPARE(text(view, 0), QStringLiteral("b\n"));
    }

    void filesChooseTheirSession()
    {
        const QString binary = m_folder->filePath(QStringLiteral("unknown.zzz"));
        writeFile(binary, QByteArray("\x7f" "ELF\2\1\1\0\0\0\0\xff\xfe", 13));
        const QString plain = m_folder->filePath(QStringLiteral("unknown.yyy"));
        writeFile(plain, "text\n");
        QCOMPARE(chooseFileSessionType({plain, plain}), SessionType::TextCompare);
        // Until a hex view is built, binary files are shown as text as well.
        const bool hasHex = SessionViewRegistry::instance().isAvailable(SessionType::HexCompare);
        QCOMPARE(chooseFileSessionType({binary, binary}), hasHex ? SessionType::HexCompare : SessionType::TextCompare);
    }

    void pathsOnTheCommandLineOpenHere()
    {
        writeFile(m_folder->filePath(QStringLiteral("a.c")), "int a; // x\n");
        writeFile(m_folder->filePath(QStringLiteral("b.c")), "int a; // y\n");
        Program program(m_folder->filePath(QStringLiteral("config")), m_folder->filePath(QStringLiteral("p.ini")));
        program.start({.arguments = {QStringLiteral("a.c"), QStringLiteral("b.c")},
                       .folder = m_folder->path(),
                       .activationToken = {}});
        TextCompareView* view = nullptr;
        QVERIFY(QTest::qWaitFor(
            [&] {
                for (MainWindow* window : program.windows().windows()) {
                    view = qobject_cast<TextCompareView*>(window->currentView());
                }
                return view != nullptr && view->runner().isCurrent();
            },
            patience));
        QCOMPARE(view->side(0).format().id, QStringLiteral("builtin.c"));
        QVERIFY(view->pane(0).syntaxSource()->elementName(0, 8) == QLatin1String("Comment"));
        QVERIFY(program.windows().programCommandState(command_ids::fileFormats, nullptr).has_value());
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
            TextCompareView* view = open("// A comment\n#include <a.h>\nint main()\n{\n    return 1; // one\n}\nleft only\n"
                                         "same\n    tail\n",
                                         "// A comment\n#include <a.h>\nint main()\n{\n    return 2; // two\n}\nsame\n"
                                         "  tail\nright only\n",
                                         QStringLiteral("cpp"));
            MainWindow* window = m_manager->windowOf(view);
            window->resize(1200, 640);
            QTest::qWait(100);
            view->runCommand(ids::nextSection, false);
            view->runCommand(ids::find, false);
            view->runCommand(ids::hexDetails, true);
            view->runCommand(ids::alignmentDetails, true);
            QTest::qWait(100);
            QVERIFY(window->grab().save(target + QStringLiteral("/view-%1.png").arg(name)));
            view->runCommand(ids::hexDetails, false);
            view->runCommand(ids::alignmentDetails, false);
            view->runCommand(ids::overUnder, true);
            view->runCommand(ids::showDifferences, true);
            view->runCommand(ids::lineNumbers, true);
            QTest::qWait(100);
            QVERIFY(window->grab().save(target + QStringLiteral("/over-under-%1.png").arg(name)));
            view->runCommand(ids::overUnder, false);
            view->runCommand(ids::sideBySide, true);
            view->runCommand(ids::showAll, true);
            SessionSettingsDialog dialog(*view);
            dialog.show();
            auto* tabs = dialog.findChild<QTabWidget*>();
            for (int tab = 0; tab < tabs->count(); ++tab) {
                tabs->setCurrentIndex(tab);
                QTest::qWait(30);
                QVERIFY(dialog.grab().save(target + QStringLiteral("/tab%1-%2.png").arg(tab).arg(name)));
            }
            dialog.reject();
            Program program(m_folder->filePath(QStringLiteral("config")), m_folder->filePath(QStringLiteral("p.ini")));
            QPointer<SettingsWindow> settings;
            for (const char* section : {"text-editing", "next-difference", "file-view-colors"}) {
                settings = program.showSettings(nullptr, QLatin1String(section));
                QApplication::setPalette(dark ? darkPalette() : lightPalette());
                settings->resize(900, 620);
                QTest::qWait(50);
                QVERIFY(settings->grab().save(target + QStringLiteral("/%1-%2.png").arg(QLatin1String(section), name)));
            }
            delete settings;
        }
    }
};

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    chrono_compare::setUpApplication();
    QCoreApplication::setApplicationName(QStringLiteral("chrono-compare-test"));
    TestTextCompare test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_text_compare.moc"
