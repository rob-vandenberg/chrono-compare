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

#include "folders/synchronize_dialog.h"

#include "folders/folder_columns.h"

#include <QCoreApplication>
#include <QLocale>

// --- Version ------------------------------------------------------------
// synchronize_dialog.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Also when there are only prompts
// v0.0.13: Initial release

namespace chrono_compare {

namespace {

QString question(const foldersync::SyncTotals& totals)
{
    const QStringList texts = syncTotalsTexts(totals);
    if (totals.isEmpty()) {
        return QStringList(QStringList{SynchronizeDialog::tr("There is nothing to synchronize.")} + texts)
            .join(QLatin1Char('\n'));
    }
    return texts.join(QLatin1Char('\n'));
}

} // namespace

QStringList syncTotalsTexts(const foldersync::SyncTotals& totals)
{
    QStringList texts;
    const auto number = [](quint64 count) { return QLocale().toString(count); };
    const auto add = [&texts, &number](quint64 count, const QString& text) {
        if (count > 0) {
            texts.append(text.arg(number(count)));
        }
    };
    if (totals.copiesToLeft > 0) {
        texts.append(SynchronizeDialog::tr("Copy %1 file(s) to left, %2")
                         .arg(number(totals.copiesToLeft), shortSizeText(totals.bytesToLeft)));
    }
    if (totals.copiesToRight > 0) {
        texts.append(SynchronizeDialog::tr("Copy %1 file(s) to right, %2")
                         .arg(number(totals.copiesToRight), shortSizeText(totals.bytesToRight)));
    }
    add(totals.foldersToLeft, SynchronizeDialog::tr("Create %1 folder(s) on left"));
    add(totals.foldersToRight, SynchronizeDialog::tr("Create %1 folder(s) on right"));
    add(totals.deletesLeft, SynchronizeDialog::tr("Delete %1 file(s) on left"));
    add(totals.deletesRight, SynchronizeDialog::tr("Delete %1 file(s) on right"));
    add(totals.foldersDeletedLeft, SynchronizeDialog::tr("Delete %1 folder(s) on left"));
    add(totals.foldersDeletedRight, SynchronizeDialog::tr("Delete %1 folder(s) on right"));
    add(totals.prompts, SynchronizeDialog::tr("Prompt for %1 file(s)"));
    add(totals.uncompared, SynchronizeDialog::tr("Leave %1 item(s) alone that could not be compared"));
    return texts;
}

SynchronizeDialog::SynchronizeDialog(const QString& title, const foldersync::SyncTotals& totals, QWidget* parent)
    : operations::OperationDialog(title, question(totals), parent)
{
    setAcceptable(!totals.isEmpty());
}

} // namespace chrono_compare
