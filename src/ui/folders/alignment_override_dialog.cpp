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

#include "folders/alignment_override_dialog.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// alignment_override_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

AlignmentOverrideDialog::AlignmentOverrideDialog(const AlignmentOverride& item, QWidget* parent)
    : QDialog(parent)
    , m_left(new QLineEdit(item.left))
    , m_right(new QLineEdit(item.right))
    , m_regularExpression(new QCheckBox(tr("Regular &expression")))
    , m_folder(new QLineEdit(item.onlyInFolder))
{
    setWindowTitle(tr("Alignment Override"));
    m_regularExpression->setChecked(item.regularExpression);
    setScaledMinimumWidth(m_left, 320);
    auto* layout = new QVBoxLayout(this);
    const auto add = [layout](const QString& caption, QLineEdit* edit) {
        auto* label = new QLabel(caption);
        label->setBuddy(edit);
        layout->addWidget(label);
        layout->addWidget(edit);
    };
    add(tr("Align &left file (or folder):"), m_left);
    add(tr("with &right file (or folder):"), m_right);
    layout->addWidget(m_regularExpression);
    add(tr("Limit to this &folder:"), m_folder);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    const auto update = [this, buttons] {
        const bool isGood = !m_regularExpression->isChecked() || QRegularExpression(m_left->text()).isValid();
        buttons->button(QDialogButtonBox::Ok)
            ->setEnabled(isGood && !m_left->text().isEmpty() && !m_right->text().isEmpty());
    };
    connect(m_left, &QLineEdit::textChanged, this, update);
    connect(m_right, &QLineEdit::textChanged, this, update);
    connect(m_regularExpression, &QCheckBox::toggled, this, update);
    update();
}

AlignmentOverride AlignmentOverrideDialog::alignmentOverride() const
{
    return {m_left->text(), m_right->text(), m_regularExpression->isChecked(), m_folder->text().trimmed()};
}

} // namespace chrono_compare
