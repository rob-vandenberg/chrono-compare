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

#include "operations/new_folder_dialog.h"

#include "operations/rename_mask.h"

#include <QDir>
#include <QFormLayout>
#include <QLineEdit>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// new_folder_dialog.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

NewFolderDialog::NewFolderDialog(const QStringList& parentFolders, QWidget* parent)
    : OperationDialog(tr("New Folder"), tr("Create a folder in:\n%1").arg(parentFolders.join(QLatin1Char('\n'))),
                      parent)
    , m_parentFolders(parentFolders)
    , m_name(new QLineEdit)
{
    m_name->setObjectName(QStringLiteral("name"));
    auto* form = new QFormLayout;
    form->addRow(tr("&Name:"), m_name);
    content()->addLayout(form);
    connect(m_name, &QLineEdit::textChanged, this,
            [this](const QString& name) { setAcceptable(isValidFileName(name)); });
    setAcceptable(false);
}

QStringList NewFolderDialog::paths() const
{
    QStringList paths;
    for (const QString& folder : m_parentFolders)
        paths.append(QDir(folder).filePath(m_name->text()));
    return paths;
}

} // namespace chrono_compare::operations
