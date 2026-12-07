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

#include "operations/folder_target_dialog.h"

#include "remote/browse_button.h"
#include "remote/profile_browser.h"
#include "remote/remote_address.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

// --- Version ------------------------------------------------------------
// folder_target_dialog.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.7: Initial release

namespace chrono_compare::operations {

FolderTargetDialog::FolderTargetDialog(const Setup& setup, QWidget* parent)
    : OperationDialog(setup.moves ? tr("Move to Folder") : tr("Copy to Folder"),
                      setup.moves ? tr("Move %1").arg(describe(setup.selection))
                                  : tr("Copy %1").arg(describe(setup.selection)),
                      parent)
    , m_baseFolder(setup.baseFolder)
    , m_folder(new QComboBox)
    , m_structure(new QButtonGroup(this))
{
    m_folder->setObjectName(QStringLiteral("folder"));
    m_folder->setEditable(true);
    m_folder->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_folder->addItems(setup.recentFolders);
    m_folder->lineEdit()->selectAll();
    auto* button = new QToolButton;
    button->setText(tr("..."));
    button->setToolTip(tr("Browse for Folder"));
    connect(button, &QToolButton::clicked, this, &FolderTargetDialog::browse);
    addProfileMenu(button, [this] {
        ProfileBrowser::ask(ProfileBrowser::Mode::Folder, folder().isEmpty() ? m_baseFolder : folder(), this,
                            [this](const QString& chosen) { m_folder->setEditText(chosen); });
    });
    auto* label = new QLabel(tr("&To folder:"));
    label->setBuddy(m_folder);
    auto* row = new QHBoxLayout;
    row->addWidget(m_folder);
    row->addWidget(button);
    content()->addWidget(label);
    content()->addLayout(row);

    const std::pair<FolderStructure, QString> choices[] = {
        {FolderStructure::KeepRelative, tr("Keep &relative folder structure")},
        {FolderStructure::KeepBase, tr("Keep &base folder structure")},
        {FolderStructure::DoNotKeep, tr("&Don't keep folder structure")},
    };
    for (const auto& [structure, text] : choices) {
        auto* choice = new QRadioButton(text);
        choice->setChecked(structure == setup.structure);
        m_structure->addButton(choice, int(structure));
        content()->addWidget(choice);
    }
    m_includeHidden = addIncludeHidden(setup.includeHidden);
    m_includeHidden->setVisible(setup.selection.folders > 0);

    const auto check = [this] { setAcceptable(!folder().isEmpty()); };
    connect(m_folder, &QComboBox::editTextChanged, this, check);
    check();
}

QString FolderTargetDialog::folder() const
{
    QString text = m_folder->currentText();
    if (text.trimmed().isEmpty())
        return {};
    if (text == QLatin1String("~") || text.startsWith(QLatin1String("~/")))
        text.replace(0, 1, QDir::homePath());
    if (remote::isRemotePath(text))
        return remote::absolutePath(text);
    if (QDir::isRelativePath(text) && m_baseFolder.isEmpty())
        return {};
    if (remote::isRemotePath(m_baseFolder) && QDir::isRelativePath(text))
        return remote::absolutePath(remote::joined(m_baseFolder, text));
    return remote::absolutePath(text, m_baseFolder);
}

FolderStructure FolderTargetDialog::structure() const
{
    return FolderStructure(m_structure->checkedId());
}

bool FolderTargetDialog::includeHidden() const
{
    return m_includeHidden->isChecked();
}

void FolderTargetDialog::browse()
{
    const QString start = folder().isEmpty() ? m_baseFolder : folder();
    const QString chosen = QFileDialog::getExistingDirectory(this, tr("Browse for Folder"), start);
    if (!chosen.isEmpty())
        m_folder->setEditText(chosen);
}

} // namespace chrono_compare::operations
