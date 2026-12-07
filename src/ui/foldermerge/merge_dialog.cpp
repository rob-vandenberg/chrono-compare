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

#include "foldermerge/merge_dialog.h"

#include "folders/folder_columns.h"

#include <QLocale>

// --- Version ------------------------------------------------------------
// merge_dialog.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

using foldermerge::MergeTotals;

namespace {

QString question(const MergeTotals& totals, const QString& output)
{
    QStringList texts{MergeDialog::tr("To: %1").arg(output)};
    if (totals.doesNothing()) {
        texts.append(MergeDialog::tr("There is nothing to merge automatically."));
    }
    return (texts + mergeTotalsTexts(totals)).join(QLatin1Char('\n'));
}

} // namespace

QStringList mergeTotalsTexts(const MergeTotals& totals)
{
    QStringList texts;
    const auto number = [](quint64 count) { return QLocale().toString(count); };
    const auto add = [&texts, &number](quint64 count, const QString& text) {
        if (count > 0) {
            texts.append(text.arg(number(count)));
        }
    };
    if (totals.copies > 0) {
        texts.append(MergeDialog::tr("Copy %1 file(s), %2").arg(number(totals.copies), shortSizeText(totals.bytes)));
    }
    add(totals.folders, MergeDialog::tr("Create %1 folder(s), as far as they are not there"));
    add(totals.automatic, MergeDialog::tr("Merge %1 file(s) automatically"));
    add(totals.deletes, MergeDialog::tr("Delete %1 item(s), as far as they are there"));
    add(totals.conflicts, MergeDialog::tr("Leave %1 conflict(s) to you"));
    add(totals.uncompared, MergeDialog::tr("Leave %1 item(s) alone that could not be compared"));
    return texts;
}

MergeDialog::MergeDialog(const QString& title, const MergeTotals& totals, const QString& output, QWidget* parent)
    : operations::OperationDialog(title, question(totals, output), parent)
{
    setAcceptable(!totals.doesNothing());
}

} // namespace chrono_compare
