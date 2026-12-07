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

#include "hex/hex_view_options.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// hex_layout_dialog.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

class QSpinBox;

namespace chrono_compare {

// How many bytes stand next to each other.
class HexLayoutDialog : public QDialog
{
    Q_OBJECT

public:
    explicit HexLayoutDialog(const HexViewOptions& options, QWidget* parent = nullptr);

    void store(HexViewOptions& options) const;

private:
    QSpinBox* m_perRow;
    QSpinBox* m_perGroup;
};

} // namespace chrono_compare
