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

#include "foldermerge/merge_settings_tabs.h"

#include "folders/folder_session_record.h"
#include "folders/folder_settings_tabs.h"
#include "foldermerge/merge_session_record.h"
#include "frame/command_icon.h"
#include "settings/path_edit.h"

#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// merge_settings_tabs.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

using namespace folders;
using foldermerge::MergeTarget;

namespace {

// The folders of a merge, and where it goes to.
class MergeSpecsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    MergeSpecsTab();

    QString caption() const override { return tr("Specs"); }
    bool isSpecs() const override { return true; }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    PathEdit* m_left = new PathEdit(PathEdit::Kind::Folder);
    PathEdit* m_right = new PathEdit(PathEdit::Kind::Folder);
    PathEdit* m_center = new PathEdit(PathEdit::Kind::Folder);
    PathEdit* m_output = new PathEdit(PathEdit::Kind::Folder);
    QButtonGroup* m_targets = new QButtonGroup(this);
    QPlainTextEdit* m_description = new QPlainTextEdit;
};

MergeSpecsTab::MergeSpecsTab()
{
    auto* layout = new QVBoxLayout(this);
    const auto add = [layout](const QString& text, QWidget* widget) {
        auto* label = new QLabel(text);
        label->setBuddy(widget);
        layout->addWidget(label);
        layout->addWidget(widget);
    };
    auto* copyDown = new QToolButton;
    copyDown->setIcon(artIcon(QStringLiteral("folder-copy-down")));
    copyDown->setToolTip(tr("Copy Left to Right"));
    auto* swap = new QToolButton;
    swap->setIcon(artIcon(QStringLiteral("folder-swap")));
    swap->setToolTip(tr("Swap Sides"));
    connect(copyDown, &QToolButton::clicked, this, [this] { m_right->setPath(m_left->path()); });
    connect(swap, &QToolButton::clicked, this, [this] {
        const QString left = m_left->path();
        m_left->setPath(m_right->path());
        m_right->setPath(left);
    });
    add(tr("&Left folder:"), m_left);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(copyDown);
    buttons->addWidget(swap);
    buttons->addStretch();
    layout->addLayout(buttons);
    add(tr("&Right folder:"), m_right);
    add(tr("&Center folder:"), m_center);
    auto* targets = new QHBoxLayout;
    targets->addWidget(new QLabel(tr("Merge to:")));
    const auto addTarget = [this, targets](const QString& text, MergeTarget target) {
        auto* button = new QRadioButton(text);
        m_targets->addButton(button, static_cast<int>(target));
        targets->addWidget(button);
    };
    addTarget(tr("Left"), MergeTarget::Left);
    addTarget(tr("Right"), MergeTarget::Right);
    addTarget(tr("Other:"), MergeTarget::Other);
    layout->addLayout(targets);
    layout->addWidget(m_output);
    add(tr("&Description:"), m_description);
    m_description->setTabChangesFocus(true);
    connect(m_targets, &QButtonGroup::idToggled, this, [this] {
        m_output->setEnabled(m_targets->checkedId() == static_cast<int>(MergeTarget::Other));
    });
}

void MergeSpecsTab::load(const SessionRecord& record)
{
    const FolderSettings settings = folderSettingsOf(record);
    m_left->setPath(settings.sides[index(Side::Left)].folder);
    m_right->setPath(settings.sides[index(Side::Right)].folder);
    m_center->setPath(settings.sides[index(Side::Center)].folder);
    m_output->setPath(settings.output.folder);
    m_targets->button(static_cast<int>(mergeSettingsOf(record).target))->setChecked(true);
    m_description->setPlainText(record.description);
}

void MergeSpecsTab::store(SessionRecord& record) const
{
    FolderSettings settings = folderSettingsOf(record);
    settings.sides[index(Side::Left)].folder = m_left->path();
    settings.sides[index(Side::Right)].folder = m_right->path();
    settings.sides[index(Side::Center)].folder = m_center->path();
    settings.output.folder = m_output->path();
    settings.description = m_description->toPlainText();
    storeFolderSettings(settings, record);
    foldermerge::MergeSettings merge = mergeSettingsOf(record);
    merge.target = static_cast<MergeTarget>(m_targets->checkedId());
    storeMergeSettings(merge, record);
}

} // namespace

SessionSettingsTabs* createMergeSettingsTabs(QWidget* parent)
{
    return new SessionSettingsTabs({new MergeSpecsTab, createFolderComparisonTab(), createFolderHandlingTab(),
                                    createFolderNameFiltersTab(), createFolderOtherFiltersTab(),
                                    createFolderMiscTab(nullptr, false)},
                                   parent);
}

} // namespace chrono_compare

#include "merge_settings_tabs.moc"
