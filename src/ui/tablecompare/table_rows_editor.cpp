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

#include "tablecompare/table_rows_editor.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QFormLayout>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// table_rows_editor.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr int largestSkew = 1000000;

} // namespace

TableRowsEditor::TableRowsEditor(QWidget* parent)
    : QWidget(parent)
    , m_method(new QButtonGroup(this))
    , m_never(new QCheckBox(tr("&Never align differences")))
    , m_skew(new QSpinBox)
    , m_closeness(new QCheckBox(tr("Use &closeness matching")))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    const auto add = [&](TableRowMethod method, const QString& text) {
        auto* button = new QRadioButton(text);
        m_method->addButton(button, int(method));
        layout->addWidget(button);
    };
    add(TableRowMethod::Unaligned, tr("&Unaligned"));
    add(TableRowMethod::Standard, tr("&Standard alignment"));
    add(TableRowMethod::Myers, tr("&Myers O(ND) alignment"));
    add(TableRowMethod::Patience, tr("&Patience Diff alignment"));
    add(TableRowMethod::Sorted, tr("S&ort rows before alignment"));
    m_skew->setRange(1, largestSkew);
    auto* skew = new QFormLayout;
    skew->addRow(tr("S&kew tolerance:"), m_skew);
    layout->addWidget(m_never);
    layout->addLayout(skew);
    layout->addWidget(m_closeness);
    connect(m_method, &QButtonGroup::idToggled, this, &TableRowsEditor::updateEnabled);
    connect(m_method, &QButtonGroup::idClicked, this, &TableRowsEditor::changed);
    connect(m_never, &QCheckBox::toggled, this, &TableRowsEditor::updateEnabled);
    setRows({});
}

void TableRowsEditor::setRows(const TableRowAlignment& rows)
{
    m_method->button(int(rows.method))->setChecked(true);
    m_never->setChecked(rows.neverAlignDifferences);
    m_skew->setValue(rows.skewTolerance);
    m_closeness->setChecked(rows.closenessMatching);
    updateEnabled();
}

TableRowAlignment TableRowsEditor::rows() const
{
    return {TableRowMethod(std::max(0, m_method->checkedId())), m_never->isChecked(), m_skew->value(),
            m_closeness->isChecked()};
}

void TableRowsEditor::updateEnabled()
{
    const auto method = TableRowMethod(std::max(0, m_method->checkedId()));
    const bool isStandard = method == TableRowMethod::Standard || method == TableRowMethod::Sorted;
    m_never->setEnabled(method != TableRowMethod::Unaligned);
    m_skew->setEnabled(isStandard);
    m_closeness->setEnabled((isStandard || method == TableRowMethod::Patience) && !m_never->isChecked());
}

} // namespace chrono_compare
