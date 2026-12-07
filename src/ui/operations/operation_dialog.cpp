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

#include "operations/operation_dialog.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// operation_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.7: Initial release

namespace chrono_compare::operations {

OperationDialog::OperationDialog(const QString& title, const QString& sentence, QWidget* parent)
    : QDialog(parent)
    , m_content(new QVBoxLayout)
    , m_buttons(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel))
{
    setWindowTitle(title);
    auto* layout = new QVBoxLayout(this);
    if (!sentence.isEmpty()) {
        auto* label = new QLabel(sentence);
        label->setTextFormat(Qt::PlainText); // a file name may look like markup
        label->setWordWrap(true);
        layout->addWidget(label);
    }
    layout->addLayout(m_content);
    layout->addStretch();
    layout->addWidget(m_buttons);
    connect(m_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    setScaledMinimumWidth(this, 420);
}

QString OperationDialog::describe(const SelectionSummary& selection)
{
    if (!selection.onlyName.isEmpty())
        return tr("\"%1\"").arg(selection.onlyName);
    if (selection.folders == 0)
        return tr("%1 file(s)").arg(selection.files);
    if (selection.files == 0)
        return tr("%1 folder(s)").arg(selection.folders);
    return tr("%1 file(s) and %2 folder(s)").arg(selection.files).arg(selection.folders);
}

QCheckBox* OperationDialog::addIncludeHidden(bool checked)
{
    auto* box = new QCheckBox(tr("&Include hidden items"));
    box->setToolTip(tr("Also what the display filters and file filters hide inside the folders"));
    box->setChecked(checked);
    m_content->addWidget(box);
    return box;
}

void OperationDialog::setAcceptable(bool acceptable)
{
    m_buttons->button(QDialogButtonBox::Ok)->setEnabled(acceptable);
}

void OperationDialog::setAcceptText(const QString& text)
{
    m_buttons->button(QDialogButtonBox::Ok)->setText(text);
}

} // namespace chrono_compare::operations
