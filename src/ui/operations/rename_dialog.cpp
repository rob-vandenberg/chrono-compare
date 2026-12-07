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

#include "operations/rename_dialog.h"

#include "operations/rename_mask.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QVBoxLayout>

#include <algorithm>

// --- Version ------------------------------------------------------------
// rename_dialog.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

RenameDialog::RenameDialog(const QStringList& names, QWidget* parent)
    : OperationDialog(tr("Rename"),
                      tr("Rename %1").arg(describe({names.size(), 0, names.size() == 1 ? names.first() : QString()})),
                      parent)
    , m_names(names)
    , m_overlap(overlapMask(names))
    , m_dosCompatible(new QRadioButton(tr("&DOS compatible")))
    , m_regularExpressions(new QRadioButton(tr("&Regular expressions")))
    , m_oldMask(new QLineEdit)
    , m_newMask(new QLineEdit)
    , m_message(new QLabel)
{
    m_oldMask->setObjectName(QStringLiteral("oldMask"));
    m_newMask->setObjectName(QStringLiteral("newMask"));
    auto* action = new QGroupBox(tr("Action"));
    auto* actions = new QVBoxLayout(action);
    actions->addWidget(m_dosCompatible);
    actions->addWidget(m_regularExpressions);
    m_dosCompatible->setChecked(true);
    content()->addWidget(action);
    auto* form = new QFormLayout;
    form->addRow(tr("&Old mask:"), m_oldMask);
    form->addRow(tr("&New mask:"), m_newMask);
    content()->addLayout(form);
    m_message->setTextFormat(Qt::PlainText);
    m_message->setWordWrap(true);
    content()->addWidget(m_message);

    connect(m_dosCompatible, &QRadioButton::toggled, this, &RenameDialog::changeKind);
    connect(m_oldMask, &QLineEdit::textChanged, this, &RenameDialog::update);
    connect(m_newMask, &QLineEdit::textChanged, this, &RenameDialog::update);
    changeKind();
    m_newMask->setFocus();
    // The extension mostly stays.
    const qsizetype period = m_overlap.lastIndexOf(u'.');
    m_newMask->setSelection(0, int(period > 0 ? period : m_overlap.size()));
}

void RenameDialog::changeKind()
{
    const bool dos = m_dosCompatible->isChecked();
    m_oldMask->setReadOnly(dos);
    m_oldMask->setText(dos ? m_overlap : QString());
    m_newMask->setText(dos ? m_overlap : QString());
    update();
}

void RenameDialog::update()
{
    QString message;
    if (m_dosCompatible->isChecked()) {
        m_newNames = namesFromMask(m_names, m_newMask->text());
    } else if (m_oldMask->text().isEmpty()) {
        m_newNames = m_names;
    } else {
        m_newNames = namesFromExpression(m_names, m_oldMask->text(), m_newMask->text(), &message).value_or(m_names);
    }
    const auto wrong = std::find_if_not(m_newNames.begin(), m_newNames.end(), isValidFileName);
    if (message.isEmpty() && wrong != m_newNames.end())
        message = tr("\"%1\" is not a valid name.").arg(*wrong);
    m_message->setText(message);
    setAcceptable(message.isEmpty() && m_newNames != m_names);
}

} // namespace chrono_compare::operations
