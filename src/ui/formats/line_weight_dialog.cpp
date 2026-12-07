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

#include "formats/line_weight_dialog.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
#include <QSpinBox>

// --- Version ------------------------------------------------------------
// line_weight_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.6: Initial release

namespace chrono_compare {

LineWeightDialog::LineWeightDialog(const FormatLineWeight& weight, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Line Weight"));
    auto* form = new QFormLayout(this);
    m_text = new QLineEdit(weight.text);
    m_matchCase = new QCheckBox(tr("&Match character case"));
    m_matchCase->setChecked(weight.matchCase);
    m_regularExpression = new QCheckBox(tr("&Regular expression"));
    m_regularExpression->setChecked(weight.regularExpression);
    m_priority = new QSpinBox;
    m_priority->setRange(1, 100);
    m_priority->setValue(weight.priority);
    m_problem = new QLabel;
    m_problem->setWordWrap(true);
    m_problem->setVisible(false);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(tr("&Text matching:"), m_text);
    form->addRow(QString(), m_matchCase);
    form->addRow(QString(), m_regularExpression);
    form->addRow(tr("&Priority:"), m_priority);
    form->addRow(m_problem);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &LineWeightDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &LineWeightDialog::reject);
    setScaledWindowSize(this, {400, 0});
}

FormatLineWeight LineWeightDialog::weight() const
{
    return {m_text->text(), m_regularExpression->isChecked(), m_matchCase->isChecked(), m_priority->value()};
}

void LineWeightDialog::accept()
{
    QString problem;
    if (m_text->text().isEmpty()) {
        problem = tr("Enter the text to be matched.");
    } else if (const QRegularExpression expression(m_text->text());
               m_regularExpression->isChecked() && !expression.isValid()) {
        problem = tr("The regular expression is not valid: %1.").arg(expression.errorString());
    }
    m_problem->setText(problem);
    m_problem->setVisible(!problem.isEmpty());
    if (problem.isEmpty()) {
        QDialog::accept();
    }
}

} // namespace chrono_compare
