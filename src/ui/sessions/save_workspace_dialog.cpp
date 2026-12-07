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


#include "sessions/save_workspace_dialog.h"

#include "sessions/workspace_store.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// save_workspace_dialog.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

SaveWorkspaceDialog::SaveWorkspaceDialog(const WorkspaceStore& store, QWidget* parent)
    : QDialog(parent)
    , m_store(store)
    , m_name(new QComboBox)
{
    setWindowTitle(tr("Save Workspace As"));
    m_name->setEditable(true);
    m_name->addItems(store.names());
    m_name->setEditText(QString());
    m_name->setMinimumContentsLength(30);
    auto* label = new QLabel(tr("Workspace &name:"));
    label->setBuddy(m_name);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(label);
    layout->addWidget(m_name);
    layout->addStretch(1);
    layout->addWidget(buttons);
    QPushButton* ok = buttons->button(QDialogButtonBox::Ok);
    ok->setEnabled(false);
    connect(m_name, &QComboBox::editTextChanged, this, [this, ok] { ok->setEnabled(!name().isEmpty()); });
    connect(buttons, &QDialogButtonBox::accepted, this, &SaveWorkspaceDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QString SaveWorkspaceDialog::name() const
{
    return m_name->currentText().trimmed();
}

void SaveWorkspaceDialog::accept()
{
    if (!m_store.contains(name())
        || QMessageBox::question(this, windowTitle(), tr("Replace the workspace \"%1\"?").arg(name()))
               == QMessageBox::Yes) {
        QDialog::accept();
    }
}

} // namespace chrono_compare
