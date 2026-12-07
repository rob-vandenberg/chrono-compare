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

#include "tablecompare/table_display.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_display.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

TableDisplay::TableDisplay(TableSession& session, QObject* parent)
    : QObject(parent)
    , m_session(session)
{
    connect(&session, &TableSession::comparisonChanged, this, &TableDisplay::rebuild);
}

void TableDisplay::setFilter(const Filter& filter)
{
    if (m_filter != filter) {
        m_filter = filter;
        rebuild();
    }
}

void TableDisplay::setSheet(int sheet)
{
    if (sheet != m_sheet && sheet >= 0 && sheet < sheetCount()) {
        emit sheetAboutToChange();
        m_sheet = sheet;
        rebuild();
        emit sheetChanged();
    }
}

const TableSheetComparison* TableDisplay::compared() const
{
    const TableComparison& comparison = m_session.comparison();
    return m_sheet < int(comparison.size()) ? &comparison[size_t(m_sheet)] : nullptr;
}

void TableDisplay::rebuild()
{
    m_rows.clear();
    m_columns.clear();
    if (m_sheet >= std::max(1, sheetCount()) && sheetCount() > 0) {
        m_sheet = 0;
    }
    if (const TableSheetComparison* sheet = compared()) {
        // Without a comparison there are no differences to choose by.
        const Show show = m_session.hasBothSides() ? m_filter.show : Show::All;
        for (int i = 0; i < int(sheet->rows.size()); ++i) {
            const bool differs = shown(sheet->rows[size_t(i)].kind) != DifferenceKind::Same;
            if (show == Show::All || (show == Show::Differences && differs) || (show == Show::Same && !differs)) {
                m_rows.push_back(i);
            }
        }
        for (int i = 0; i < int(sheet->columns.size()); ++i) {
            const TableComparedColumn& column = sheet->columns[size_t(i)];
            if (!m_filter.hideSameColumns || !m_session.hasBothSides() || column.namesDiffer
                || shown(column.kind) != DifferenceKind::Same) {
                m_columns.push_back(i);
            }
        }
    }
    emit changed();
}

const TableComparedRow& TableDisplay::row(int index) const
{
    return compared()->rows[size_t(m_rows[size_t(index)])];
}

int TableDisplay::displayRow(int source) const
{
    return int(std::ranges::lower_bound(m_rows, source) - m_rows.begin());
}

int TableDisplay::fileRow(TableSide side, int index) const
{
    if (index < 0 || index >= rowCount()) {
        return -1;
    }
    return side == TableSide::Left ? row(index).left : row(index).right;
}

int TableDisplay::displayRowOf(TableSide side, int fileRow) const
{
    for (int i = 0; i < rowCount(); ++i) {
        if (this->fileRow(side, i) == fileRow) {
            return i;
        }
    }
    return -1;
}

int TableDisplay::fileRowBefore(TableSide side, int index) const
{
    const std::vector<TableComparedRow>& rows = compared()->rows;
    for (int i = index < rowCount() ? sourceRow(index) - 1 : int(rows.size()) - 1; i >= 0; --i) {
        const int own = side == TableSide::Left ? rows[size_t(i)].left : rows[size_t(i)].right;
        if (own >= 0) {
            return own;
        }
    }
    return -1;
}

const TableComparedColumn& TableDisplay::column(int index) const
{
    return compared()->columns[size_t(m_columns[size_t(index)])];
}

int TableDisplay::fileColumn(TableSide side, int index) const
{
    if (index < 0 || index >= columnCount()) {
        return -1;
    }
    const TablePair& place = column(index).place;
    return side == TableSide::Left ? place.left : place.right;
}

QString TableDisplay::columnName(TableSide side, int index) const
{
    const int own = fileColumn(side, index);
    if (own < 0) {
        return {};
    }
    const QString name = side == TableSide::Left ? column(index).leftName : column(index).rightName;
    return name.isEmpty() ? columnLetter(own) : name.simplified();
}

DifferenceKind TableDisplay::shown(DifferenceKind kind) const
{
    return m_filter.ignoreUnimportant && kind == DifferenceKind::Unimportant ? DifferenceKind::Same : kind;
}

DifferenceKind TableDisplay::cellKind(int row, int column) const
{
    return shown(m_session.cellKind(m_sheet, this->row(row), sourceColumn(column)));
}

} // namespace chrono_compare
