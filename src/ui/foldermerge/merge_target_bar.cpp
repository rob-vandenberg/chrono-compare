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

#include "foldermerge/merge_target_bar.h"

#include "folders/folder_path_bar.h"
#include "settings/scaled_sizes.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>

// --- Version ------------------------------------------------------------
// merge_target_bar.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.1.23: Every size follows the scale
// v0.0.15: Initial release

namespace chrono_compare {

using foldermerge::MergeTarget;

MergeTargetBar::MergeTargetBar(QSettings& settings, QWidget* parent)
    : QWidget(parent)
    , m_targets(new QButtonGroup(this))
    , m_output(new FolderPathBar(folders::Side::Center, settings))
{
    m_output->showBrowseOnly(true);
    m_output->setPlaceholder(tr("Enter path here"));
    m_output->setMayBeEmpty(true);
    auto* layout = new QHBoxLayout(this);
    setScaledMargins(layout, {6, 1, 0, 2});
    layout->addWidget(new QLabel(tr("Merge to:")));
    const auto add = [this, layout](const QString& text, MergeTarget target) {
        auto* button = new QRadioButton(text);
        button->setFocusPolicy(Qt::TabFocus);
        m_targets->addButton(button, static_cast<int>(target));
        layout->addWidget(button);
    };
    add(tr("Left"), MergeTarget::Left);
    add(tr("Right"), MergeTarget::Right);
    add(tr("Other:"), MergeTarget::Other);
    layout->addWidget(m_output, 1);
    connect(m_targets, &QButtonGroup::idClicked, this, [this] {
        m_output->setEnabled(target() == MergeTarget::Other);
        emit targetChosen();
    });
    connect(m_output, &FolderPathBar::pathEntered, this, &MergeTargetBar::targetChosen);
    connect(m_output, &FolderPathBar::browseRequested, this, &MergeTargetBar::browseRequested);
    connect(m_output, &FolderPathBar::browseUsingProfileRequested, this,
            &MergeTargetBar::browseUsingProfileRequested);
}

void MergeTargetBar::show(MergeTarget target, const QString& output)
{
    m_targets->button(static_cast<int>(target))->setChecked(true);
    m_output->setPath(output);
    m_output->setEnabled(target == MergeTarget::Other);
}

MergeTarget MergeTargetBar::target() const
{
    return static_cast<MergeTarget>(m_targets->checkedId());
}

QString MergeTargetBar::output() const
{
    return m_output->path();
}

} // namespace chrono_compare
