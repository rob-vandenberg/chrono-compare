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

#include "tablecompare/table_session.h"

// --- Version ------------------------------------------------------------
// table_display.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// Which rows and columns of the session are on display, and of which sheet.
class TableDisplay : public QObject
{
    Q_OBJECT

public:
    enum class Show { All, Differences, Same, None };
    struct Filter
    {
        Show show = Show::All;
        bool ignoreUnimportant = false;
        bool hideSameColumns = false;

        bool operator==(const Filter& other) const = default;
    };

    explicit TableDisplay(TableSession& session, QObject* parent = nullptr);

    TableSession& session() const { return m_session; }
    const Filter& filter() const { return m_filter; }
    void setFilter(const Filter& filter);

    int sheet() const { return m_sheet; }
    int sheetCount() const { return int(m_session.comparison().size()); }
    void setSheet(int sheet);
    // Null when nothing is compared.
    const TableSheetComparison* compared() const;

    int rowCount() const { return int(m_rows.size()); }
    const TableComparedRow& row(int index) const;
    // The row of the comparison, and the one on display at it or after it.
    int sourceRow(int index) const { return m_rows[size_t(index)]; }
    int displayRow(int source) const;
    // The row in the file of one side; -1: a gap.
    int fileRow(TableSide side, int index) const;
    // The row on display with this row of the file; -1: it is not there.
    int displayRowOf(TableSide side, int fileRow) const;
    // The nearest row of that side's file above, also when it is not on display; -1: none.
    int fileRowBefore(TableSide side, int index) const;

    int columnCount() const { return int(m_columns.size()); }
    int sourceColumn(int index) const { return m_columns[size_t(index)]; }
    const TableComparedColumn& column(int index) const;
    // The column in the file of one side; -1: none.
    int fileColumn(TableSide side, int index) const;
    QString columnName(TableSide side, int index) const;

    // The kind as it is shown: unimportant differences may count as none.
    DifferenceKind shown(DifferenceKind kind) const;
    DifferenceKind rowKind(int index) const { return shown(row(index).kind); }
    DifferenceKind cellKind(int row, int column) const;
    // Of the rows of the comparison.
    QList<bool> differenceRows() const;

signals:
    void changed(); // which rows and columns there are, or what they hold
    void sheetAboutToChange();
    void sheetChanged();

private:
    void rebuild();

    TableSession& m_session;
    Filter m_filter;
    int m_sheet = 0;
    std::vector<int> m_rows;
    std::vector<int> m_columns;
};

} // namespace chrono_compare
