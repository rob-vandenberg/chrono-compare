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

#include "tablecompare/table_settings.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// table_column_dialog.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLineEdit;
class QSpinBox;

namespace chrono_compare {

// How the cells of a column are compared. For the default there is no key and nothing to fall back on.
class TableColumnDialog : public QDialog
{
    Q_OBJECT

public:
    TableColumnDialog(const TableColumnHandling& handling, const TableColumnHandling& usual, bool isDefault,
                      QWidget* parent = nullptr);

    TableColumnHandling handling() const;

private:
    void show(const TableColumnHandling& handling);
    void updateEnabled();

    const TableColumnHandling m_usual;
    QCheckBox* m_key;
    QCheckBox* m_useDefault;
    QWidget* m_own;
    QComboBox* m_type;
    QCheckBox* m_unimportant;
    QCheckBox* m_case;
    QCheckBox* m_whitespace;
    QLineEdit* m_numeric;
    QSpinBox* m_date;
    QComboBox* m_dateUnit;
};

// What the list of columns tells of it.
QString tableColumnSummary(const TableColumnHandling& handling);

} // namespace chrono_compare
