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

#include "folders/compare_contents_dialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// compare_contents_dialog.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

using folders::ContentMethod;

CompareContentsDialog::CompareContentsDialog(ContentMethod method, QWidget* parent)
    : QDialog(parent)
    , m_crc(new QRadioButton(tr("&CRC comparison")))
    , m_binary(new QRadioButton(tr("&Binary comparison")))
    , m_rules(new QRadioButton(tr("&Rules-based comparison")))
{
    setWindowTitle(tr("Compare Contents"));
    m_crc->setChecked(method == ContentMethod::Crc);
    m_binary->setChecked(method == ContentMethod::Binary);
    m_rules->setChecked(method == ContentMethod::Rules);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Start"));
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Compare the contents of the selected items using:")));
    layout->addWidget(m_crc);
    layout->addWidget(m_binary);
    layout->addWidget(m_rules);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

ContentMethod CompareContentsDialog::method() const
{
    if (m_crc->isChecked()) {
        return ContentMethod::Crc;
    }
    return m_binary->isChecked() ? ContentMethod::Binary : ContentMethod::Rules;
}

} // namespace chrono_compare
