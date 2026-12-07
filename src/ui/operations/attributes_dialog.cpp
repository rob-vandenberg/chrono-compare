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

#include "operations/attributes_dialog.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <algorithm>

// --- Version ------------------------------------------------------------
// attributes_dialog.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

AttributesDialog::AttributesDialog(const SelectionSummary& selection, const QList<quint32>& modes, QWidget* parent)
    : OperationDialog(tr("Attributes"), tr("Change the permissions of %1").arg(describe(selection)), parent)
{
    const QString who[] = {tr("Owner"), tr("Group"), tr("Others")};
    const QString what[] = {tr("Read"), tr("Write"), tr("Execute")};
    auto* grid = new QGridLayout;
    for (int row = 0; row < 3; ++row) {
        grid->addWidget(new QLabel(who[row]), row, 0);
        for (int column = 0; column < 3; ++column) {
            const int index = row * 3 + column;
            const quint32 bit = 0400u >> index;
            const auto having = std::count_if(modes.begin(), modes.end(), [bit](quint32 mode) { return mode & bit; });
            auto* box = new QCheckBox(what[column]);
            box->setAccessibleName(QStringLiteral("%1 %2").arg(who[row], what[column]));
            if (having > 0 && having < modes.size()) {
                box->setTristate(true); // in between: each keeps its own
                box->setCheckState(Qt::PartiallyChecked);
            } else {
                box->setChecked(having > 0);
            }
            m_boxes[std::size_t(index)] = box;
            grid->addWidget(box, row, column + 1);
        }
    }
    content()->addLayout(grid);
}

quint32 AttributesDialog::boxesIn(Qt::CheckState state) const
{
    quint32 bits = 0;
    for (std::size_t i = 0; i < m_boxes.size(); ++i) {
        if (m_boxes[i]->checkState() == state)
            bits |= 0400u >> i;
    }
    return bits;
}

quint32 AttributesDialog::permissionsToSet() const
{
    return boxesIn(Qt::Checked);
}

quint32 AttributesDialog::permissionsToClear() const
{
    return boxesIn(Qt::Unchecked);
}

} // namespace chrono_compare::operations
