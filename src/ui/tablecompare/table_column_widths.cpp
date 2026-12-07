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

#include "tablecompare/table_column_widths.h"

#include "settings/program_scale.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_column_widths.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr double usualWidth = 100;
constexpr double narrowest = 12;
constexpr double widestAtFirst = 260;
constexpr double widestEver = 4000;
constexpr int rowsLookedAtFirst = 200;
constexpr int rowsLookedAt = 5000;

} // namespace

TableColumnWidths::TableColumnWidths(TableDisplay& display, QObject* parent)
    : QObject(parent)
    , m_display(display)
{
    connect(&display, &TableDisplay::changed, this, &TableColumnWidths::measure);
    measure();
}

void TableColumnWidths::measure()
{
    m_starts.assign(1, 0);
    for (int column = 0; column < m_display.columnCount(); ++column) {
        m_starts.push_back(m_starts.back() + width(column));
    }
    emit changed();
}

double TableColumnWidths::width(int column) const
{
    return m_widths.value(m_display.sheet()).value(m_display.sourceColumn(column), usualWidth);
}

int TableColumnWidths::left(int column) const
{
    return scaledSize(m_starts[size_t(std::clamp(column, 0, int(m_starts.size()) - 1))]);
}

int TableColumnWidths::total() const
{
    return left(int(m_starts.size()) - 1);
}

int TableColumnWidths::columnAt(int x) const
{
    int low = 0;
    int high = int(m_starts.size()) - 1;
    if (x < 0 || x >= total()) {
        return -1;
    }
    while (high - low > 1) {
        const int middle = (low + high) / 2;
        (left(middle) <= x ? low : high) = middle;
    }
    return low;
}

void TableColumnWidths::setWidth(int column, double atFullSize)
{
    if (column >= 0 && column < m_display.columnCount()) {
        m_widths[m_display.sheet()].insert(m_display.sourceColumn(column),
                                           std::clamp(atFullSize, narrowest, widestEver));
        measure();
    }
}

double TableColumnWidths::neededWidth(const TableLook& look, int column, int sampledRows, double widest) const
{
    double needed = narrowest;
    const double spot = 3.0 * look.widthOf(QString());
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        const TableSheet* sheet = m_display.session().sheet(side, m_display.sheet());
        const int own = m_display.fileColumn(side, column);
        if (sheet == nullptr || own < 0) {
            continue;
        }
        needed = std::max(needed, look.widthOf(m_display.columnName(side, column)) + spot);
        const int last = std::min(int(sheet->rows.size()), sampledRows);
        for (int row = sheet->headerRows; row < last && needed < widest; ++row) {
            needed = std::max(needed, look.widthOf(sheet->cells(row).value(own)));
        }
    }
    return std::min(needed, widest);
}

void TableColumnWidths::fit(const TableLook& look, bool all)
{
    QHash<int, double>& widths = m_widths[m_display.sheet()];
    for (int column = 0; column < m_display.columnCount(); ++column) {
        const int source = m_display.sourceColumn(column);
        if (all) {
            widths.insert(source, neededWidth(look, column, rowsLookedAt, widestEver));
        } else if (!widths.contains(source)) {
            widths.insert(source, neededWidth(look, column, rowsLookedAtFirst, widestAtFirst));
        }
    }
    measure();
}

void TableColumnWidths::fitColumn(const TableLook& look, int column)
{
    setWidth(column, neededWidth(look, column, rowsLookedAt, widestEver));
}

void TableColumnWidths::clear()
{
    m_widths.clear();
    measure();
}

} // namespace chrono_compare
