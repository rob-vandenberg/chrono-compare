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

#include "folders/folder_info_dialog.h"

#include "folders/folder_columns.h"
#include "settings/scaled_sizes.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QTableWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// folder_info_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.13: Notes below the numbers
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

struct InfoLine
{
    QString caption;
    ItemStatus left;
    ItemStatus right;
};

} // namespace

FolderInfoDialog::FolderInfoDialog(const FolderStatistics& statistics, const QString& left, const QString& right,
                                   QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Folder Compare Info"));
    const SideStatistics& leftSide = statistics.sides[index(Side::Left)];
    const SideStatistics& rightSide = statistics.sides[index(Side::Right)];
    const QList<InfoLine> lines{
        {tr("Same"), ItemStatus::Same, ItemStatus::Same},
        {tr("Newer"), ItemStatus::LeftNewer, ItemStatus::RightNewer},
        {tr("Older"), ItemStatus::RightNewer, ItemStatus::LeftNewer},
        {tr("Different"), ItemStatus::Different, ItemStatus::Different},
        {tr("Orphans"), ItemStatus::LeftOrphan, ItemStatus::RightOrphan},
        {tr("Not compared"), ItemStatus::Unknown, ItemStatus::Unknown},
        {tr("Errors"), ItemStatus::Error, ItemStatus::Error},
    };
    auto* table = new QTableWidget(static_cast<int>(lines.size()) + 2, 4);
    table->setHorizontalHeaderLabels({tr("Left files"), tr("Left bytes"), tr("Right files"), tr("Right bytes")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setFocusPolicy(Qt::NoFocus);
    QStringList captions;
    const QLocale locale;
    const auto put = [table, &locale](int row, int column, qint64 number) {
        auto* item = new QTableWidgetItem(locale.toString(number));
        item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        table->setItem(row, column, item);
    };
    int row = 0;
    for (const InfoLine& line : lines) {
        captions.append(line.caption);
        put(row, 0, static_cast<qint64>(leftSide.filesByStatus[index(line.left)]));
        put(row, 1, leftSide.bytesByStatus[index(line.left)]);
        put(row, 2, static_cast<qint64>(rightSide.filesByStatus[index(line.right)]));
        put(row, 3, rightSide.bytesByStatus[index(line.right)]);
        ++row;
    }
    captions.append(tr("All files"));
    put(row, 0, static_cast<qint64>(leftSide.files));
    put(row, 1, leftSide.bytes);
    put(row, 2, static_cast<qint64>(rightSide.files));
    put(row, 3, rightSide.bytes);
    ++row;
    captions.append(tr("Folders"));
    put(row, 0, static_cast<qint64>(leftSide.folders));
    put(row, 2, static_cast<qint64>(rightSide.folders));
    table->setVerticalHeaderLabels(captions);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    const auto label = [](const QString& text) {
        auto* made = new QLabel(text);
        made->setTextFormat(Qt::PlainText);
        made->setWordWrap(true);
        return made;
    };
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(label(tr("Left: %1").arg(left)));
    layout->addWidget(label(tr("Right: %1").arg(right)));
    layout->addWidget(table, 1);
    layout->addWidget(label(tr("Files with only unimportant differences: %1")
                                .arg(locale.toString(static_cast<qulonglong>(statistics.unimportant)))));
    layout->addWidget(label(tr("Files excluded by filters: %1")
                                .arg(locale.toString(static_cast<qulonglong>(statistics.excludedFiles)))));
    if (!statistics.isWhole) {
        layout->addWidget(label(tr("Not all folders were scanned yet.")));
    }
    layout->addWidget(buttons);
    setScaledWindowSize(this, {560, 440});
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void FolderInfoDialog::addNotes(const QStringList& notes)
{
    auto* label = new QLabel(notes.join(QLatin1Char('\n')));
    label->setTextFormat(Qt::PlainText);
    qobject_cast<QVBoxLayout*>(layout())->insertWidget(0, label);
}

} // namespace chrono_compare
