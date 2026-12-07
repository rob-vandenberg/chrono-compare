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

#include "operations/delete_dialog.h"

#include "remote/remote_profile.h"

#include <QCheckBox>
#include <QLabel>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// delete_dialog.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: A warning when folders on an FTP server are deleted
// v0.0.7: Initial release

namespace chrono_compare::operations {

DeleteDialog::DeleteDialog(const Setup& setup, QWidget* parent)
    : OperationDialog(tr("Delete"), tr("Delete %1").arg(describe(setup.selection)), parent)
    , m_left(new QCheckBox(tr("&Left: %1").arg(setup.leftFolder)))
    , m_right(new QCheckBox(tr("&Right: %1").arg(setup.rightFolder)))
    , m_useTrash(new QCheckBox(tr("&Use trash if possible")))
    , m_ftpLinks(new QLabel(
          tr("Some FTP servers show links as folders. Deleting such a folder also deletes the files it leads to.")))
{
    const bool bothSides = setup.leftItems > 0 && setup.rightItems > 0;
    const bool chosen = !bothSides || !setup.requireSide;
    m_left->setChecked(chosen && setup.leftItems > 0);
    m_right->setChecked(chosen && setup.rightItems > 0);
    m_left->setEnabled(setup.leftItems > 0);
    m_right->setEnabled(setup.rightItems > 0);
    m_useTrash->setChecked(setup.useTrash);
    content()->addWidget(m_left);
    content()->addWidget(m_right);
    content()->addWidget(m_useTrash);
    m_includeHidden = addIncludeHidden(setup.includeHidden);
    m_includeHidden->setVisible(setup.selection.folders > 0);
    m_ftpLinks->setObjectName(QStringLiteral("ftpLinksWarning"));
    m_ftpLinks->setWordWrap(true);
    content()->addWidget(m_ftpLinks);
    const bool leftFtpFolders = setup.leftFolders > 0 && remote::isFtpPlace(setup.leftFolder);
    const bool rightFtpFolders = setup.rightFolders > 0 && remote::isFtpPlace(setup.rightFolder);

    setAcceptText(tr("&Delete"));
    // The warning stands while what is to be deleted holds a folder on an FTP server.
    const auto check = [this, leftFtpFolders, rightFtpFolders] {
        setAcceptable(left() || right());
        m_ftpLinks->setVisible((left() && leftFtpFolders) || (right() && rightFtpFolders));
    };
    connect(m_left, &QCheckBox::toggled, this, check);
    connect(m_right, &QCheckBox::toggled, this, check);
    check();
}

bool DeleteDialog::left() const
{
    return m_left->isChecked();
}

bool DeleteDialog::right() const
{
    return m_right->isChecked();
}

bool DeleteDialog::useTrash() const
{
    return m_useTrash->isChecked();
}

bool DeleteDialog::includeHidden() const
{
    return m_includeHidden->isChecked();
}

} // namespace chrono_compare::operations
