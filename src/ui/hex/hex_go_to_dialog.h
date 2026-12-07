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

#include <QDialog>

// --- Version ------------------------------------------------------------
// hex_go_to_dialog.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

class QLineEdit;
class QPushButton;
class QRadioButton;

namespace chrono_compare {

// Asks for a byte address.
class HexGoToDialog : public QDialog
{
    Q_OBJECT

public:
    explicit HexGoToDialog(qint64 current, QWidget* parent = nullptr);

    // -1: what is written is no address.
    qint64 offset() const;
    QLineEdit* addressEdit() const { return m_address; }

private:
    QLineEdit* m_address;
    QRadioButton* m_hexadecimal;
    QRadioButton* m_decimal;
    QPushButton* m_ok;
};

} // namespace chrono_compare
