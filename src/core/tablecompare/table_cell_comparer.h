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

#include "compare/line_detail.h"
#include "tablecompare/table_settings.h"
#include "tablecompare/table_values.h"

// --- Version ------------------------------------------------------------
// table_cell_comparer.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// What a cell is compared and sorted by.
struct TableCellKey
{
    enum class Kind { Empty, Number, Date, Text };

    Kind kind = Kind::Empty;
    double number = 0;
    QString text{};
};

int compareKeys(const TableCellKey& left, const TableCellKey& right);

// Compares cells as the handling of their column says.
class TableCellComparer
{
public:
    TableCellComparer(const TableValueReader& left, const TableValueReader& right)
        : m_left(left)
        , m_right(right)
    {
    }

    DifferenceKind compare(const QString& left, const QString& right, const TableColumnHandling& handling) const;
    TableCellKey key(const QString& cell, bool isLeft, const TableColumnHandling& handling) const;
    // Equal for cells without an important difference, as far as a text can say that.
    QString alignmentText(const QString& cell, bool isLeft, const TableColumnHandling& handling) const;

private:
    TableValueReader m_left;
    TableValueReader m_right;
};

} // namespace chrono_compare
