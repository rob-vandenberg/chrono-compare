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

#include "tablecompare/table_editor.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// table_dialogs.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

class QComboBox;
class QSpinBox;

namespace chrono_compare {

// Asks for the row and the column to go to.
class TableGoToDialog : public QDialog
{
    Q_OBJECT

public:
    TableGoToDialog(const TableDisplay& display, TableCursor& cursor, QWidget* parent = nullptr);

    void accept() override;

private:
    const TableDisplay& m_display;
    TableCursor& m_cursor;
    QSpinBox* m_row;
    QComboBox* m_column;
};

// Asks what the rows are sorted by.
class TableSortDialog : public QDialog
{
    Q_OBJECT

public:
    TableSortDialog(const TableDisplay& display, const TableCursor& cursor, QWidget* parent = nullptr);

    TableEditor::SortOrder order() const;

private:
    QComboBox* m_column;
    QComboBox* m_direction;
};

// Comparison statistics.
class TableInfoDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TableInfoDialog(const TableDisplay& display, QWidget* parent = nullptr);
};

} // namespace chrono_compare
