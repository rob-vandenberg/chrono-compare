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

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// folder_handling_tab.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.13: A tab of the Session Settings dialog
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int longestInterval = 9999;
constexpr int indentWidth = 20;

class HandlingTab : public FolderSettingsTab
{
    Q_OBJECT

public:
    explicit HandlingTab(QWidget* parent);

    QString caption() const override { return tr("Handling"); }
    void loadSettings(const FolderSettings& settings) override;
    void storeSettings(FolderSettings& settings) const override;

private:
    QCheckBox* m_scan = new QCheckBox(tr("Automatically scan subfolders in &background"));
    QCheckBox* m_scanOrphans = new QCheckBox(tr("Automatically scan top-level &orphan subfolders"));
    QCheckBox* m_expand = new QCheckBox(tr("&Expand subfolders when loading session"));
    QCheckBox* m_expandDifferent = new QCheckBox(tr("Only expand subfolders with &differences"));
    QComboBox* m_archives = new QComboBox;
    QCheckBox* m_touch = new QCheckBox(tr("&Touch local files when copying to an FTP site"));
    QCheckBox* m_followLinks = new QCheckBox(tr("&Follow symbolic links"));
    QSpinBox* m_interval = new QSpinBox;
    QComboBox* m_unit = new QComboBox;
};

HandlingTab::HandlingTab(QWidget* parent)
    : FolderSettingsTab(parent)
{
    const auto indented = [](QWidget* widget) {
        auto* layout = new QHBoxLayout;
        addScaledSpacing(layout, indentWidth);
        layout->addWidget(widget, 1);
        return layout;
    };
    m_archives->addItems({tr("As files"), tr("As folders once opened"), tr("As folders always")});
    m_unit->addItems({tr("Seconds"), tr("Minutes"), tr("Hours")});
    m_interval->setRange(0, longestInterval);
    auto* archives = new QHBoxLayout;
    archives->addWidget(m_archives);
    archives->addStretch();
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    auto* refresh = new QHBoxLayout;
    refresh->addWidget(m_interval);
    refresh->addWidget(m_unit);
    refresh->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Folder handling:")));
    layout->addWidget(m_scan);
    layout->addLayout(indented(m_scanOrphans));
    layout->addWidget(m_expand);
    layout->addLayout(indented(m_expandDifferent));
    layout->addWidget(new QLabel(tr("Archive handling (e.g. zip files):")));
    layout->addLayout(archives);
    layout->addWidget(line);
    layout->addWidget(new QLabel(tr("File handling:")));
    layout->addWidget(m_touch);
    layout->addWidget(m_followLinks);
    layout->addWidget(new QLabel(tr("Automatic refresh:")));
    layout->addLayout(refresh);
    layout->addStretch();
    m_scanOrphans->setEnabled(false);
    m_expandDifferent->setEnabled(false);
    connect(m_scan, &QCheckBox::toggled, m_scanOrphans, &QWidget::setEnabled);
    connect(m_expand, &QCheckBox::toggled, m_expandDifferent, &QWidget::setEnabled);
}

void HandlingTab::loadSettings(const FolderSettings& settings)
{
    const HandlingSettings& handling = settings.handling;
    m_scan->setChecked(handling.scanInBackground);
    m_scanOrphans->setChecked(handling.scanTopLevelOrphans);
    m_expand->setChecked(handling.expandWhenLoading);
    m_expandDifferent->setChecked(handling.expandOnlyWithDifferences);
    m_archives->setCurrentIndex(static_cast<int>(handling.archives));
    m_touch->setChecked(handling.touchLocalFilesAfterUpload);
    m_followLinks->setChecked(handling.followLinks);
    m_interval->setValue(handling.refreshInterval);
    m_unit->setCurrentIndex(static_cast<int>(handling.refreshUnit));
}

void HandlingTab::storeSettings(FolderSettings& settings) const
{
    HandlingSettings& handling = settings.handling;
    handling.scanInBackground = m_scan->isChecked();
    handling.scanTopLevelOrphans = m_scanOrphans->isChecked();
    handling.expandWhenLoading = m_expand->isChecked();
    handling.expandOnlyWithDifferences = m_expandDifferent->isChecked();
    handling.archives = static_cast<ArchiveHandling>(m_archives->currentIndex());
    handling.touchLocalFilesAfterUpload = m_touch->isChecked();
    handling.followLinks = m_followLinks->isChecked();
    handling.refreshInterval = m_interval->value();
    handling.refreshUnit = static_cast<RefreshUnit>(m_unit->currentIndex());
}

} // namespace

FolderSettingsTab* createFolderHandlingTab(QWidget* parent)
{
    return new HandlingTab(parent);
}

} // namespace chrono_compare

#include "folder_handling_tab.moc"
