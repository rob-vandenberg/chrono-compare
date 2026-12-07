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

#pragma once

#include "compare/compare_control.h"
#include "tablecompare/table_cell_comparer.h"
#include "tablecompare/table_document.h"

#include <optional>

// --- Version ------------------------------------------------------------
// table_comparison.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// Two rows beside each other, by their places in the files; -1: none.
struct TableComparedRow
{
    int left = -1;
    int right = -1;
    DifferenceKind kind = DifferenceKind::Same;

    bool isOrphan() const { return left < 0 || right < 0; }
};

struct TableComparedColumn
{
    TablePair place{};
    TableColumnHandling handling{};
    DifferenceKind kind = DifferenceKind::Same; // of rows on both sides
    QString leftName{};                         // empty: the letter
    QString rightName{};
    bool namesDiffer = false;
};

struct TableStatistics
{
    int sameRows = 0;
    int unimportantRows = 0;
    int importantRows = 0; // on both sides
    int leftOrphans = 0;
    int rightOrphans = 0;

    int differenceRows(bool ignoreUnimportant) const
    {
        return importantRows + leftOrphans + rightOrphans + (ignoreUnimportant ? 0 : unimportantRows);
    }
};

// One comparison sheet.
struct TableSheetComparison
{
    TablePair place{}; // of the sheets in the files
    QString name{};
    std::vector<TableComparedColumn> columns{};
    std::vector<TableComparedRow> rows{};
    TableStatistics statistics{};

    // The strongest difference of the rows and the names of the columns.
    DifferenceKind kind() const;
};

struct TableCompareRequest
{
    TableSheets left{};
    TableSheets right{};
    TableValueReader leftReader{};
    TableValueReader rightReader{};
    TableSessionSettings settings{};
    QMap<int, QList<ManualAlignment>> alignments{}; // by comparison sheet; places in the files
    bool isAlone = false;                           // one side has no file: nothing differs
};

using TableComparison = std::vector<TableSheetComparison>;

// Nothing when cancelled.
std::optional<TableComparison> compareTables(const TableCompareRequest& request, const CompareControl& control);

// The kind of a pair of rows; what differs is added to the kinds of the columns when they are given.
DifferenceKind compareTableRows(const TableSheet& left, const TableSheet& right, int leftRow, int rightRow,
                                const std::vector<TableComparedColumn>& columns, const TableCellComparer& comparer,
                                std::vector<TableComparedColumn>* counted = nullptr);

TableStatistics tableStatistics(const std::vector<TableComparedRow>& rows);

// The rows after an edit of one side: those that are gone are taken out, new ones stand alone or beside the
// row of the other side that `partners` gives for their place. Nothing is compared.
void followTableEdit(std::vector<TableComparedRow>& rows, bool isLeft, int sheet, const TableEdit& edit,
                     const QHash<int, int>& partners = {});

} // namespace chrono_compare
