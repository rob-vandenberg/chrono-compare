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

#include "tablecompare/table_display.h"
#include "tablecompare/table_look.h"

#include <QHash>

// --- Version ------------------------------------------------------------
// table_column_widths.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// How wide the columns are, at 100%; both panes have the same.
class TableColumnWidths : public QObject
{
    Q_OBJECT

public:
    explicit TableColumnWidths(TableDisplay& display, QObject* parent = nullptr);

    // Where a column on display starts and ends, as it is drawn.
    int left(int column) const;
    int right(int column) const { return left(column + 1); }
    int total() const;
    // The column at this place; -1: none.
    int columnAt(int x) const;
    void setWidth(int column, double atFullSize);
    double width(int column) const;

    // Those that have no width yet; `all`: every column, as wide as its cells need.
    void fit(const TableLook& look, bool all);
    void fitColumn(const TableLook& look, int column);
    void clear();

signals:
    void changed();

private:
    double neededWidth(const TableLook& look, int column, int sampledRows, double widest) const;
    void measure();

    TableDisplay& m_display;
    QHash<int, QHash<int, double>> m_widths; // by sheet and column of the comparison
    std::vector<double> m_starts;            // of the columns on display, at 100%
};

} // namespace chrono_compare
