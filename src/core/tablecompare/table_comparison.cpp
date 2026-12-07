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

#include "tablecompare/table_comparison.h"

#include "tablecompare/table_alignment.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_comparison.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

QStringList sheetNames(const TableSheets& sheets)
{
    QStringList names;
    for (const auto& sheet : sheets) {
        names.append(sheet->name);
    }
    return names;
}

QString shownName(const TableCompareRequest& request, const TablePair& place)
{
    const QString left = place.left < 0 ? QString() : request.left[size_t(place.left)]->name;
    const QString right = place.right < 0 ? QString() : request.right[size_t(place.right)]->name;
    if (request.isAlone || left == right) {
        return left.isEmpty() ? right : left;
    }
    return QStringLiteral("%1/%2").arg(place.left < 0 ? QStringLiteral("-") : left,
                                       place.right < 0 ? QStringLiteral("-") : right);
}

// As many names as there are columns; columns without one are told apart by their place.
QStringList alignmentNames(const TableSheet* sheet, int count)
{
    QStringList names = sheet == nullptr ? QStringList() : sheet->columnNames();
    while (names.size() < count) {
        names.append(QString());
    }
    return names.mid(0, count);
}

std::vector<TableComparedColumn> columnsOf(const TableCompareRequest& request, int number, const TableSheet* left,
                                           const TableSheet* right)
{
    const TableSheetSettings settings = request.settings.sheet(number);
    const int leftCount = left == nullptr ? 0 : left->columnCount();
    const int rightCount = right == nullptr ? 0 : right->columnCount();
    TableNameAlignment alignment = settings.columnAlignment;
    const bool haveNames =
        left != nullptr && right != nullptr && left->headerRows > 0 && right->headerRows > 0;
    if (alignment != TableNameAlignment::Custom && !haveNames) {
        alignment = TableNameAlignment::Unaligned;
    }
    const QStringList leftNames = alignmentNames(left, leftCount);
    const QStringList rightNames = alignmentNames(right, rightCount);
    const QList<TablePair> places = alignByNames(leftNames, rightNames, alignment, settings.customColumns);
    std::vector<TableComparedColumn> columns;
    for (const TablePair& place : places) {
        TableComparedColumn column;
        column.place = place;
        column.handling = request.settings.handlingOf(number, place);
        column.leftName = place.left < 0 ? QString() : leftNames.at(place.left);
        column.rightName = place.right < 0 ? QString() : rightNames.at(place.right);
        column.namesDiffer = haveNames && (column.leftName != column.rightName || place.left < 0 || place.right < 0);
        columns.push_back(column);
    }
    return columns;
}

TableSheetComparison compareSheet(const TableCompareRequest& request, int number, const TablePair& place,
                                  const CompareControl& control)
{
    const TableSheet* left = place.left < 0 ? nullptr : request.left[size_t(place.left)].get();
    const TableSheet* right = place.right < 0 ? nullptr : request.right[size_t(place.right)].get();
    TableSheetComparison result;
    result.place = place;
    result.name = shownName(request, place);
    result.columns = columnsOf(request, number, left, right);
    stopIfCancelled(control);
    if (left == nullptr || right == nullptr) {
        const TableSheet* only = left == nullptr ? right : left;
        for (int row = only->headerRows; row < int(only->rows.size()); ++row) {
            result.rows.push_back({left == nullptr ? -1 : row, left == nullptr ? row : -1,
                                   request.isAlone ? DifferenceKind::Same : DifferenceKind::Important});
        }
        if (request.isAlone) {
            for (TableComparedColumn& column : result.columns) {
                column.namesDiffer = false;
            }
        }
    } else {
        const TableCellComparer comparer(request.leftReader, request.rightReader);
        const std::vector<TableComparedColumn> columns = result.columns;
        result.rows = alignTableRows({*left, *right, columns, comparer, request.settings.rowsOf(number),
                                      request.alignments.value(number)},
                                     control);
        for (size_t i = 0; i < result.rows.size(); ++i) {
            if ((i & 1023) == 0) {
                reportProgress(control, int(50 + 50 * i / result.rows.size()));
            }
            TableComparedRow& row = result.rows[i];
            row.kind = row.isOrphan() ? DifferenceKind::Important
                                      : compareTableRows(*left, *right, row.left, row.right, columns, comparer,
                                                         &result.columns);
        }
    }
    result.statistics = tableStatistics(result.rows);
    return result;
}

} // namespace

DifferenceKind TableSheetComparison::kind() const
{
    const bool namesDiffer = std::ranges::any_of(columns, &TableComparedColumn::namesDiffer);
    if (namesDiffer || statistics.differenceRows(true) > 0) {
        return DifferenceKind::Important;
    }
    return statistics.unimportantRows > 0 ? DifferenceKind::Unimportant : DifferenceKind::Same;
}

DifferenceKind compareTableRows(const TableSheet& left, const TableSheet& right, int leftRow, int rightRow,
                                const std::vector<TableComparedColumn>& columns, const TableCellComparer& comparer,
                                std::vector<TableComparedColumn>* counted)
{
    const QString& leftText = left.rows[size_t(leftRow)].text;
    const QString& rightText = right.rows[size_t(rightRow)].text;
    if (leftText == rightText && left.syntax == right.syntax
        && std::ranges::all_of(columns, [](const TableComparedColumn& column) {
               return column.place.left == column.place.right;
           })) {
        return DifferenceKind::Same;
    }
    const QStringList leftCells = left.syntax.cells(leftText);
    const QStringList rightCells = right.syntax.cells(rightText);
    DifferenceKind strongest = DifferenceKind::Same;
    for (size_t i = 0; i < columns.size(); ++i) {
        const TableComparedColumn& column = columns[i];
        const DifferenceKind kind = comparer.compare(leftCells.value(column.place.left),
                                                     rightCells.value(column.place.right), column.handling);
        strongest = std::max(strongest, kind);
        if (counted != nullptr) {
            (*counted)[i].kind = std::max((*counted)[i].kind, kind);
        }
    }
    return strongest;
}

TableStatistics tableStatistics(const std::vector<TableComparedRow>& rows)
{
    TableStatistics statistics;
    for (const TableComparedRow& row : rows) {
        if (row.kind == DifferenceKind::Same) {
            ++statistics.sameRows;
        } else if (row.isOrphan()) {
            ++(row.left < 0 ? statistics.rightOrphans : statistics.leftOrphans);
        } else if (row.kind == DifferenceKind::Unimportant) {
            ++statistics.unimportantRows;
        } else {
            ++statistics.importantRows;
        }
    }
    return statistics;
}

std::optional<TableComparison> compareTables(const TableCompareRequest& request, const CompareControl& control)
{
    try {
        const QList<TablePair> places = alignByNames(sheetNames(request.left), sheetNames(request.right),
                                                     request.settings.sheetAlignment, request.settings.customSheets);
        TableComparison comparison;
        for (int number = 0; number < places.size(); ++number) {
            CompareControl part = control;
            if (control.progress) {
                part.progress = [&control, number, count = places.size()](int percent) {
                    control.progress(int((100 * number + percent) / count));
                };
            }
            comparison.push_back(compareSheet(request, number, places.at(number), part));
        }
        return comparison;
    } catch (const CompareCancelled&) {
        return std::nullopt;
    }
}

void followTableEdit(std::vector<TableComparedRow>& rows, bool isLeft, int sheet, const TableEdit& edit,
                     const QHash<int, int>& partners)
{
    const auto own = [isLeft](TableComparedRow& row) -> int& { return isLeft ? row.left : row.right; };
    const auto other = [isLeft](TableComparedRow& row) -> int& { return isLeft ? row.right : row.left; };
    struct Change
    {
        int first;
        int removed;
        int inserted;
        int shift; // of the rows after it
    };
    std::vector<Change> changes;
    int shift = 0;
    for (const TableSplice& splice : edit) {
        if (splice.sheet == sheet && splice.removed != int(splice.inserted.size())) {
            shift += int(splice.inserted.size()) - splice.removed;
            changes.push_back({splice.first, splice.removed, int(splice.inserted.size()), shift});
        }
    }
    if (changes.empty()) {
        return;
    }
    // Where each row of this side went; a splice keeps its first rows as far as it has both.
    const auto newPlace = [&changes](int row) {
        const auto after = std::ranges::upper_bound(changes, row, {}, &Change::first);
        if (after == changes.begin()) {
            return row;
        }
        const Change& change = *std::prev(after);
        const int before = after - 1 == changes.begin() ? 0 : std::prev(after, 2)->shift;
        if (row < change.first + change.removed) {
            return row - change.first < change.inserted ? row + before : -1;
        }
        return row + change.shift;
    };
    std::vector<TableComparedRow> result;
    QHash<int, size_t> byOther; // rows without a partner on this side
    QHash<int, size_t> byOwn;
    for (TableComparedRow row : rows) {
        if (own(row) >= 0) {
            own(row) = newPlace(own(row));
        }
        if (row.left < 0 && row.right < 0) {
            continue;
        }
        result.push_back(row);
    }
    const bool hasNew = std::ranges::any_of(changes, [](const Change& c) { return c.inserted > c.removed; });
    for (size_t i = 0; hasNew && i < result.size(); ++i) {
        if (own(result[i]) < 0) {
            byOther.insert(other(result[i]), i);
        } else {
            byOwn.insert(own(result[i]), i);
        }
    }
    // What is new goes behind the row before it in the file.
    std::vector<std::pair<size_t, TableComparedRow>> added;
    int before = 0;
    for (const Change& change : changes) {
        for (int i = std::min(change.removed, change.inserted); i < change.inserted; ++i) {
            const int place = change.first + before + i;
            const auto partner = partners.constFind(place);
            if (partner != partners.constEnd() && byOther.contains(*partner)) {
                own(result[byOther.take(*partner)]) = place;
                continue;
            }
            TableComparedRow row;
            own(row) = place;
            row.kind = DifferenceKind::Important;
            int previous = place - 1;
            while (previous >= 0 && !byOwn.contains(previous) && previous >= change.first + before) {
                --previous;
            }
            added.emplace_back(byOwn.contains(previous) ? byOwn.value(previous) + 1 : 0, row);
        }
        before = change.shift;
    }
    if (!added.empty()) {
        std::ranges::stable_sort(added, {}, &std::pair<size_t, TableComparedRow>::first);
        std::vector<TableComparedRow> merged;
        merged.reserve(result.size() + added.size());
        size_t next = 0;
        for (size_t i = 0; i <= result.size(); ++i) {
            for (; next < added.size() && added[next].first == i; ++next) {
                merged.push_back(added[next].second);
            }
            if (i < result.size()) {
                merged.push_back(result[i]);
            }
        }
        result = std::move(merged);
    }
    rows = std::move(result);
}

} // namespace chrono_compare
