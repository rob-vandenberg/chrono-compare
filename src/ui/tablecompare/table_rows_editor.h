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

#include <QWidget>

// --- Version ------------------------------------------------------------
// table_rows_editor.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

class QButtonGroup;
class QCheckBox;
class QSpinBox;

namespace chrono_compare {

// How rows are put beside each other when no column is a key.
class TableRowsEditor : public QWidget
{
    Q_OBJECT

public:
    explicit TableRowsEditor(QWidget* parent = nullptr);

    void setRows(const TableRowAlignment& rows);
    TableRowAlignment rows() const;

signals:
    void changed();

private:
    void updateEnabled();

    QButtonGroup* m_method;
    QCheckBox* m_never;
    QSpinBox* m_skew;
    QCheckBox* m_closeness;
};

} // namespace chrono_compare
