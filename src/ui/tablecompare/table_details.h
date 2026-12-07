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

#include "tablecompare/table_cursor.h"
#include "tablecompare/table_look.h"

#include <QAbstractScrollArea>

// --- Version ------------------------------------------------------------
// table_details.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// The row the person is in, of both sides below each other.
class TableDetails : public QAbstractScrollArea
{
    Q_OBJECT

public:
    TableDetails(TableDisplay& display, TableCursor& cursor, QWidget* parent = nullptr);

    void setLook(const TableLook& look);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return {0, sizeHint().height()}; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    void measure();
    QString text(TableSide side, int column) const;

    TableDisplay& m_display;
    TableCursor& m_cursor;
    TableLook m_look;
    std::vector<double> m_starts; // at 100%
};

} // namespace chrono_compare
