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
// table_pairs_editor.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

class QButtonGroup;
class QHBoxLayout;
class QTableWidget;
class QToolButton;
class QPushButton;

namespace chrono_compare {

// What stands beside each other: the sheets, or the columns of one.
class TablePairsEditor : public QWidget
{
    Q_OBJECT

public:
    // `details`: the caption of a third column; none when empty.
    TablePairsEditor(const QStringList& headings, QWidget* parent = nullptr);

    struct Items
    {
        std::array<QStringList, 2> labels{};
        std::array<QStringList, 2> names{};
        bool hasNames = true; // without them there is nothing to align by
    };
    void setItems(const Items& items, TableNameAlignment alignment, const QList<TablePair>& custom);
    TableNameAlignment alignment() const;
    QList<TablePair> custom() const { return m_custom; }
    const QList<TablePair>& pairs() const { return m_pairs; }
    // Of the row that is current; -1: none.
    int currentRow() const;
    void setDetails(const QStringList& texts);
    // Where more buttons go.
    QHBoxLayout* buttons() const { return m_buttons; }

signals:
    void changed();
    void rowActivated(int row);

private:
    void showPairs();
    void move(int step);
    void tidy();
    void updateButtons();

    Items m_items;
    QList<TablePair> m_custom;
    QList<TablePair> m_pairs;
    QButtonGroup* m_alignment;
    QTableWidget* m_table;
    QToolButton* m_up;
    QToolButton* m_down;
    QPushButton* m_tidy;
    QHBoxLayout* m_buttons;
    int m_columns;
};

} // namespace chrono_compare
