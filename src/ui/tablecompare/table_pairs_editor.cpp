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

#include "tablecompare/table_pairs_editor.h"

#include "formats/format_buttons.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QRadioButton>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// table_pairs_editor.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

TablePairsEditor::TablePairsEditor(const QStringList& headings, QWidget* parent)
    : QWidget(parent)
    , m_alignment(new QButtonGroup(this))
    , m_table(new QTableWidget)
    , m_up(newFormatButton("up", tr("Move Up")))
    , m_down(newFormatButton("down", tr("Move Down")))
    , m_tidy(new QPushButton(tr("&Tidy")))
    , m_buttons(new QHBoxLayout)
    , m_columns(int(headings.size()))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    const auto add = [&](TableNameAlignment alignment, const QString& text) {
        auto* button = new QRadioButton(text);
        m_alignment->addButton(button, int(alignment));
        layout->addWidget(button);
    };
    add(TableNameAlignment::Unaligned, tr("&Unaligned"));
    add(TableNameAlignment::ByLeftName, tr("Align by &left name"));
    add(TableNameAlignment::ByRightName, tr("Align by &right name"));
    add(TableNameAlignment::Custom, tr("&Custom alignment"));
    m_table->setColumnCount(m_columns);
    m_table->setHorizontalHeaderLabels(headings);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_table->setWordWrap(false);
    m_table->setMinimumHeight(80);
    m_tidy->setToolTip(tr("Removes the blank lines of the list"));
    layout->addWidget(m_table, 1);
    m_buttons->addWidget(m_up);
    m_buttons->addWidget(m_down);
    m_buttons->addStretch(1);
    m_buttons->addWidget(m_tidy);
    layout->addLayout(m_buttons);
    connect(m_alignment, &QButtonGroup::idClicked, this, [this](int id) {
        // The person goes on from what is shown.
        if (TableNameAlignment(id) == TableNameAlignment::Custom) {
            m_custom = m_pairs;
        }
        showPairs();
        emit changed();
    });
    connect(m_up, &QToolButton::clicked, this, [this] { move(-1); });
    connect(m_down, &QToolButton::clicked, this, [this] { move(1); });
    connect(m_tidy, &QPushButton::clicked, this, &TablePairsEditor::tidy);
    connect(m_table, &QTableWidget::currentCellChanged, this, &TablePairsEditor::updateButtons);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row) { emit rowActivated(row); });
}

TableNameAlignment TablePairsEditor::alignment() const
{
    return TableNameAlignment(std::max(0, m_alignment->checkedId()));
}

int TablePairsEditor::currentRow() const
{
    return m_table->currentRow() < m_pairs.size() ? m_table->currentRow() : -1;
}

void TablePairsEditor::setItems(const Items& items, TableNameAlignment alignment, const QList<TablePair>& custom)
{
    m_items = items;
    m_custom = custom;
    m_alignment->button(int(alignment))->setChecked(true);
    showPairs();
}

void TablePairsEditor::showPairs()
{
    const TableNameAlignment wanted = alignment();
    if (wanted == TableNameAlignment::Custom) {
        // Blank lines stay until they are tidied up.
        QList<TablePair> pairs = alignByNames(m_items.labels[0], m_items.labels[1], wanted, m_custom);
        for (qsizetype i = 0; i < m_custom.size(); ++i) {
            if (m_custom.at(i) == TablePair()) {
                pairs.insert(std::min(i, pairs.size()), TablePair());
            }
        }
        m_pairs = pairs;
        m_custom = pairs;
    } else {
        m_pairs = alignByNames(m_items.names[0], m_items.names[1],
                               m_items.hasNames ? wanted : TableNameAlignment::Unaligned, {});
    }
    const int row = m_table->currentRow();
    const int column = m_table->currentColumn();
    m_table->setRowCount(int(m_pairs.size()));
    for (int i = 0; i < m_pairs.size(); ++i) {
        const TablePair& pair = m_pairs.at(i);
        m_table->setItem(i, 0, new QTableWidgetItem(m_items.labels[0].value(pair.left)));
        m_table->setItem(i, 1, new QTableWidgetItem(m_items.labels[1].value(pair.right)));
    }
    m_table->setCurrentCell(std::min(std::max(0, row), int(m_pairs.size()) - 1), std::max(0, column));
    updateButtons();
}

void TablePairsEditor::setDetails(const QStringList& texts)
{
    for (int i = 0; m_columns > 2 && i < m_table->rowCount(); ++i) {
        m_table->setItem(i, 2, new QTableWidgetItem(texts.value(i)));
    }
}

// The place of one side alone, or the whole line from its last column.
void TablePairsEditor::move(int step)
{
    const int row = m_table->currentRow();
    const int target = row + step;
    if (row < 0 || target < 0 || row >= m_custom.size()) {
        return;
    }
    while (target >= m_custom.size()) {
        m_custom.append(TablePair());
    }
    const int column = m_table->currentColumn();
    if (column == 0 || column > 1) {
        std::swap(m_custom[row].left, m_custom[target].left);
    }
    if (column >= 1) {
        std::swap(m_custom[row].right, m_custom[target].right);
    }
    showPairs();
    m_table->setCurrentCell(target, column);
    emit changed();
}

void TablePairsEditor::tidy()
{
    m_custom.removeAll(TablePair());
    showPairs();
    emit changed();
}

void TablePairsEditor::updateButtons()
{
    const bool isCustom = alignment() == TableNameAlignment::Custom;
    m_up->setEnabled(isCustom && m_table->currentRow() > 0);
    m_down->setEnabled(isCustom && m_table->currentRow() >= 0);
    m_tidy->setEnabled(isCustom && m_custom.contains(TablePair()));
}

} // namespace chrono_compare
