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

#include "tablecompare/table_cell_comparer.h"

#include <algorithm>
#include <cmath>

// --- Version ------------------------------------------------------------
// table_cell_comparer.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

QString comparedText(const QString& cell, const TableColumnHandling& handling)
{
    const QString text = handling.ignoreWhitespace ? cell.simplified() : cell;
    return handling.ignoreCase ? text.toCaseFolded() : text;
}

// 1.1 and 1.0 differ by a tenth, though not exactly so in the machine.
bool isWithin(double left, double right, double tolerance)
{
    if (tolerance <= 0) {
        return left == right;
    }
    const double slack = 1e-12 * std::max(std::abs(left), std::abs(right));
    return std::abs(left - right) <= tolerance * (1 + 1e-9) + slack;
}

} // namespace

int compareKeys(const TableCellKey& left, const TableCellKey& right)
{
    if (left.kind != right.kind) {
        return left.kind < right.kind ? -1 : 1;
    }
    if (left.kind == TableCellKey::Kind::Text) {
        return QString::compare(left.text, right.text);
    }
    return left.number < right.number ? -1 : left.number > right.number ? 1 : 0;
}

DifferenceKind TableCellComparer::compare(const QString& left, const QString& right,
                                          const TableColumnHandling& handling) const
{
    if (left == right) {
        return DifferenceKind::Same;
    }
    if (handling.unimportant) {
        return DifferenceKind::Unimportant;
    }
    const auto judged = [](bool isAlike) { return isAlike ? DifferenceKind::Unimportant : DifferenceKind::Important; };
    if (handling.type == TableColumnHandling::Type::General) {
        const std::optional<double> leftNumber = m_left.number(left);
        const std::optional<double> rightNumber = leftNumber ? m_right.number(right) : std::nullopt;
        if (leftNumber && rightNumber) {
            return judged(isWithin(*leftNumber, *rightNumber, handling.numericTolerance));
        }
        const std::optional<qint64> leftDate = m_left.date(left);
        const std::optional<qint64> rightDate = leftDate ? m_right.date(right) : std::nullopt;
        if (leftDate && rightDate) {
            return judged(std::abs(*leftDate - *rightDate) <= handling.dateTolerance);
        }
    }
    return judged(comparedText(left, handling) == comparedText(right, handling));
}

TableCellKey TableCellComparer::key(const QString& cell, bool isLeft, const TableColumnHandling& handling) const
{
    const TableValueReader& reader = isLeft ? m_left : m_right;
    if (handling.type == TableColumnHandling::Type::General) {
        if (const std::optional<double> number = reader.number(cell)) {
            return {TableCellKey::Kind::Number, *number, {}};
        }
        if (const std::optional<qint64> date = reader.date(cell)) {
            return {TableCellKey::Kind::Date, double(*date), {}};
        }
    }
    const QString text = comparedText(cell, handling);
    return {text.isEmpty() ? TableCellKey::Kind::Empty : TableCellKey::Kind::Text, 0, text};
}

QString TableCellComparer::alignmentText(const QString& cell, bool isLeft, const TableColumnHandling& handling) const
{
    const TableCellKey own = key(cell, isLeft, handling);
    switch (own.kind) {
    case TableCellKey::Kind::Number: {
        // With a tolerance the neighbors of a value come out alike, most of them.
        const double value =
            handling.numericTolerance > 0 ? std::round(own.number / handling.numericTolerance) : own.number;
        return QString::number(value, 'g', 15);
    }
    case TableCellKey::Kind::Date:
        return QString::number(
            qint64(handling.dateTolerance > 0 ? std::round(own.number / double(handling.dateTolerance)) : own.number));
    case TableCellKey::Kind::Empty:
    case TableCellKey::Kind::Text:
        break;
    }
    return own.text;
}

} // namespace chrono_compare
