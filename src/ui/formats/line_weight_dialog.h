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

#include "formats/format_line_weight.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// line_weight_dialog.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

class QCheckBox;
class QLabel;
class QLineEdit;
class QSpinBox;

namespace chrono_compare {

// Edits one line weight.
class LineWeightDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LineWeightDialog(const FormatLineWeight& weight, QWidget* parent = nullptr);

    FormatLineWeight weight() const;
    void accept() override;

private:
    QLineEdit* m_text;
    QCheckBox* m_matchCase;
    QCheckBox* m_regularExpression;
    QSpinBox* m_priority;
    QLabel* m_problem;
};

} // namespace chrono_compare
