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

#include "hex/hex_layout_dialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSpinBox>

// --- Version ------------------------------------------------------------
// hex_layout_dialog.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

HexLayoutDialog::HexLayoutDialog(const HexViewOptions& options, QWidget* parent)
    : QDialog(parent)
    , m_perRow(new QSpinBox)
    , m_perGroup(new QSpinBox)
{
    setWindowTitle(tr("Layout"));
    m_perRow->setRange(0, 256);
    m_perRow->setSpecialValueText(tr("Automatic"));
    m_perRow->setValue(options.bytesPerRow);
    m_perGroup->setRange(0, 256);
    m_perGroup->setSpecialValueText(tr("No groups"));
    m_perGroup->setValue(options.bytesPerGroup);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* layout = new QFormLayout(this);
    layout->addRow(tr("Bytes per &row:"), m_perRow);
    layout->addRow(tr("Bytes per &group:"), m_perGroup);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void HexLayoutDialog::store(HexViewOptions& options) const
{
    options.bytesPerRow = m_perRow->value();
    options.bytesPerGroup = m_perGroup->value();
}

} // namespace chrono_compare
