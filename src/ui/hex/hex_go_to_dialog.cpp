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

#include "hex/hex_go_to_dialog.h"

#include "hex/hex_values.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>

// --- Version ------------------------------------------------------------
// hex_go_to_dialog.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

HexGoToDialog::HexGoToDialog(qint64 current, QWidget* parent)
    : QDialog(parent)
    , m_address(new QLineEdit(hexAddress(current)))
    , m_hexadecimal(new QRadioButton(tr("&Hexadecimal")))
    , m_decimal(new QRadioButton(tr("&Decimal")))
{
    setWindowTitle(tr("Go To"));
    m_hexadecimal->setChecked(true);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    auto* kinds = new QHBoxLayout;
    kinds->addWidget(m_hexadecimal);
    kinds->addWidget(m_decimal);
    kinds->addStretch();
    auto* layout = new QFormLayout(this);
    layout->addRow(tr("&Byte address:"), m_address);
    layout->addRow(QString(), kinds);
    layout->addRow(buttons);
    m_address->selectAll();
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    const auto check = [this] { m_ok->setEnabled(offset() >= 0); };
    connect(m_address, &QLineEdit::textChanged, this, check);
    connect(m_hexadecimal, &QRadioButton::toggled, this, check);
}

qint64 HexGoToDialog::offset() const
{
    QString text = m_address->text().trimmed();
    const bool isMarked = text.startsWith(QLatin1String("0x"), Qt::CaseInsensitive);
    text = isMarked ? text.mid(2) : text;
    bool isNumber = false;
    const qint64 value = text.toLongLong(&isNumber, isMarked || m_hexadecimal->isChecked() ? 16 : 10);
    return isNumber && value >= 0 ? value : -1;
}

} // namespace chrono_compare
