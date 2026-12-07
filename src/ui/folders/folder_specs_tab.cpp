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

#include "folders/folder_settings_tabs.h"
#include "frame/command_icon.h"
#include "remote/browse_button.h"
#include "remote/profile_browser.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// folder_specs_tab.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.13: A tab of the Session Settings dialog
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

class SpecsTab : public FolderSettingsTab
{
    Q_OBJECT

public:
    explicit SpecsTab(QWidget* parent);

    QString caption() const override { return tr("Specs"); }
    bool isSpecs() const override { return true; }
    void loadSettings(const FolderSettings& settings) override;
    void storeSettings(FolderSettings& settings) const override;

private:
    struct SideWidgets
    {
        QLineEdit* folder = nullptr;
        QCheckBox* disableEditing = nullptr;
    };
    SideWidgets addSide(QGridLayout* layout, int row, const QString& caption);

    SideWidgets m_left;
    SideWidgets m_right;
    QPlainTextEdit* m_description;
};

SpecsTab::SpecsTab(QWidget* parent)
    : FolderSettingsTab(parent)
    , m_description(new QPlainTextEdit)
{
    auto* layout = new QGridLayout(this);
    m_left = addSide(layout, 0, tr("&Left folder:"));
    m_right = addSide(layout, 3, tr("&Right folder:"));
    auto* copyDown = new QToolButton;
    copyDown->setIcon(artIcon(QStringLiteral("folder-copy-down")));
    copyDown->setToolTip(tr("Copy Left to Right"));
    auto* swap = new QToolButton;
    swap->setIcon(artIcon(QStringLiteral("folder-swap")));
    swap->setToolTip(tr("Swap Sides"));
    layout->addWidget(copyDown, 2, 1);
    layout->addWidget(swap, 2, 2);
    connect(copyDown, &QToolButton::clicked, this, [this] { m_right.folder->setText(m_left.folder->text()); });
    connect(swap, &QToolButton::clicked, this, [this] {
        const QString left = m_left.folder->text();
        const bool leftDisabled = m_left.disableEditing->isChecked();
        m_left.folder->setText(m_right.folder->text());
        m_left.disableEditing->setChecked(m_right.disableEditing->isChecked());
        m_right.folder->setText(left);
        m_right.disableEditing->setChecked(leftDisabled);
    });
    auto* caption = new QLabel(tr("&Description:"));
    caption->setBuddy(m_description);
    layout->addWidget(caption, 6, 0);
    layout->addWidget(m_description, 7, 0, 1, 4);
    m_description->setTabChangesFocus(true);
    layout->setColumnStretch(0, 1);
    layout->setRowStretch(7, 1);
}

SpecsTab::SideWidgets SpecsTab::addSide(QGridLayout* layout, int row, const QString& caption)
{
    SideWidgets side;
    auto* label = new QLabel(caption);
    side.folder = new QLineEdit;
    label->setBuddy(side.folder);
    auto* browse = new QToolButton;
    browse->setText(QStringLiteral("..."));
    browse->setToolTip(tr("Browse for Folder"));
    side.disableEditing = new QCheckBox(tr("Disable editing"));
    layout->addWidget(label, row, 0);
    layout->addWidget(side.folder, row + 1, 0, 1, 3);
    layout->addWidget(browse, row + 1, 3);
    layout->addWidget(side.disableEditing, row + 2, 0);
    connect(browse, &QToolButton::clicked, this, [this, edit = side.folder] {
        const QString folder = QFileDialog::getExistingDirectory(this, tr("Browse for Folder"), edit->text());
        if (!folder.isEmpty()) {
            edit->setText(folder);
        }
    });
    addProfileMenu(browse, [this, edit = side.folder] {
        ProfileBrowser::ask(ProfileBrowser::Mode::Folder, edit->text(), this,
                            [edit](const QString& folder) { edit->setText(folder); });
    });
    return side;
}

void SpecsTab::loadSettings(const FolderSettings& settings)
{
    m_left.folder->setText(settings.sides[index(Side::Left)].folder);
    m_left.disableEditing->setChecked(settings.sides[index(Side::Left)].disableEditing);
    m_right.folder->setText(settings.sides[index(Side::Right)].folder);
    m_right.disableEditing->setChecked(settings.sides[index(Side::Right)].disableEditing);
    m_description->setPlainText(settings.description);
}

void SpecsTab::storeSettings(FolderSettings& settings) const
{
    settings.sides[index(Side::Left)] = {m_left.folder->text().trimmed(), m_left.disableEditing->isChecked()};
    settings.sides[index(Side::Right)] = {m_right.folder->text().trimmed(), m_right.disableEditing->isChecked()};
    settings.description = m_description->toPlainText();
}

} // namespace

FolderSettingsTab* createFolderSpecsTab(QWidget* parent)
{
    return new SpecsTab(parent);
}

} // namespace chrono_compare

#include "folder_specs_tab.moc"
