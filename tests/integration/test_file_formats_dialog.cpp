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
#include "formats/file_format_store.h"
#include "formats/file_formats_dialog.h"

#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_file_formats_dialog.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

using namespace chrono_compare;

class TestFileFormatsDialog : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void a_changed_format_is_saved_and_restored();
    void the_list_is_ordered_and_switched();
    void a_disk_error_is_shown();

private:
    template <typename Widget>
    static Widget* find(const FileFormatsDialog& dialog, const char* name)
    {
        const QList<Widget*> found = dialog.findChildren<Widget*>(QLatin1String(name));
        for (Widget* widget : found) {
            // The tabs of every kind have the same names; the shown kind counts.
            if (widget->isVisibleTo(&dialog) || found.size() == 1) {
                return widget;
            }
        }
        return found.value(0);
    }
};

void TestFileFormatsDialog::initTestCase()
{
    setUpApplication();
}

void TestFileFormatsDialog::a_changed_format_is_saved_and_restored()
{
    QTemporaryDir folder;
    FileFormatsDialog dialog(loadFileFormats(folder.path()).formats,
                             [&folder](const FileFormatList& formats) {
                                 return saveFileFormats(folder.path(), formats);
                             });
    dialog.show();
    dialog.selectGrammar(QStringLiteral("builtin.c"));
    auto* mask = find<QLineEdit>(dialog, "formatMask");
    auto* save = find<QPushButton>(dialog, "saveFormat");
    QVERIFY(!save->isEnabled());
    const QString usual = mask->text();
    mask->setText(QStringLiteral("*.xyz"));
    find<QSpinBox>(dialog, "tabStop")->setValue(3);
    auto* items = find<QListWidget>(dialog, "grammarItems");
    const int itemCount = items->count();
    QVERIFY(items->isVisible());
    items->setCurrentRow(0);
    find<QToolButton>(dialog, "removeGrammarItem")->click();
    QVERIFY(save->isEnabled());
    save->click();
    QVERIFY(!save->isEnabled());
    dialog.reject();
    QTRY_VERIFY(!dialog.isVisible());

    const FileFormatList stored = loadFileFormats(folder.path()).formats;
    const FileFormat& changed = stored[indexOfFileFormat(stored, QStringLiteral("builtin.c"))];
    QCOMPARE(changed.mask, QStringLiteral("*.xyz"));
    QCOMPARE(changed.text.tabStop, 3);
    QCOMPARE(changed.text.grammar.size(), itemCount - 1);

    find<QPushButton>(dialog, "factoryDefaults")->click();
    QCOMPARE(mask->text(), usual);
    find<QPushButton>(dialog, "cancelFormat")->click();
    QCOMPARE(mask->text(), QStringLiteral("*.xyz"));
    find<QPushButton>(dialog, "factoryDefaults")->click();
    save->click();
    QCOMPARE(dialog.formats(), defaultFileFormats());
}

void TestFileFormatsDialog::the_list_is_ordered_and_switched()
{
    FileFormatsDialog dialog(defaultFileFormats(), [](const FileFormatList&) { return FileError(); });
    QSignalSpy changes(&dialog, &FileFormatsDialog::formatsChanged);
    auto* list = find<QTreeWidget>(dialog, "formatList");
    dialog.selectFormat(QStringLiteral("builtin.csharp"));
    find<QToolButton>(dialog, "moveUp")->click();
    QCOMPARE(indexOfFileFormat(dialog.formats(), QStringLiteral("builtin.csharp")), 1);
    QCOMPARE(list->currentItem()->text(0), QStringLiteral("C# Source"));
    list->currentItem()->setCheckState(0, Qt::Unchecked);
    QVERIFY(!dialog.formats()[1].enabled);
    list->currentItem()->setText(0, QStringLiteral("Sharp"));
    QCOMPARE(dialog.formats()[1].name, QStringLiteral("Sharp"));
    QCOMPARE(changes.count(), 3);

    // Everything Else stays where it is.
    dialog.selectFormat(QStringLiteral("builtin.everything-else.text"));
    QVERIFY(!find<QToolButton>(dialog, "moveUp")->isEnabled());
    QVERIFY(!find<QToolButton>(dialog, "removeFormat")->isEnabled());

    // Unsaved changes are asked about before another format is shown.
    dialog.selectFormat(QStringLiteral("builtin.python"));
    find<QLineEdit>(dialog, "formatMask")->setText(QStringLiteral("*.abc"));
    QTimer::singleShot(0, [] {
        qobject_cast<QMessageBox*>(QApplication::activeModalWidget())->button(QMessageBox::Save)->click();
    });
    dialog.selectFormat(QStringLiteral("builtin.csharp"));
    QCOMPARE(list->currentItem()->text(0), QStringLiteral("Sharp"));
    QCOMPARE(dialog.formats()[indexOfFileFormat(dialog.formats(), QStringLiteral("builtin.python"))].mask,
             QStringLiteral("*.abc"));
}

void TestFileFormatsDialog::a_disk_error_is_shown()
{
    FileFormatsDialog dialog(defaultFileFormats(), [](const FileFormatList&) {
        return makeFileError(FileErrorKind::DiskFull, QStringLiteral("/settings"));
    });
    dialog.show();
    QString shown;
    QTimer watcher;
    connect(&watcher, &QTimer::timeout, &watcher, [&shown] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            shown = box->text();
            box->accept();
        }
    });
    watcher.start(10);
    dialog.selectFormat(QStringLiteral("builtin.csharp"));
    find<QToolButton>(dialog, "moveUp")->click();
    dialog.reject();
    QTRY_VERIFY(shown.contains(QStringLiteral("not enough space")));
    QVERIFY(dialog.isVisible());
}

QTEST_MAIN(TestFileFormatsDialog)
#include "test_file_formats_dialog.moc"
