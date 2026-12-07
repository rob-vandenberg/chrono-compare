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

#include "folders/folder_session_record.h"
#include "foldersync/sync_session_record.h"
#include "foldersync/sync_settings_tabs.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// sync_handling_tab.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int longestInterval = 9999;

class SyncHandlingTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit SyncHandlingTab(QWidget* parent);

    QString caption() const override { return tr("Handling"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    QCheckBox* m_emptyFolders = new QCheckBox(tr("Sync &empty folders"));
    QCheckBox* m_expand = new QCheckBox(tr("E&xpand subfolders when loading session"));
    QCheckBox* m_archives = new QCheckBox(tr("Sync within &archives (e.g. zip files)"));
    QCheckBox* m_trash = new QCheckBox(tr("&Delete to trash if possible"));
    QCheckBox* m_touch = new QCheckBox(tr("&Touch local files when copying to an FTP site"));
    QCheckBox* m_followLinks = new QCheckBox(tr("&Follow symbolic links"));
    QSpinBox* m_interval = new QSpinBox;
    QComboBox* m_unit = new QComboBox;
};

SyncHandlingTab::SyncHandlingTab(QWidget* parent)
    : SessionSettingsTab(parent)
{
    const auto line = [] {
        auto* frame = new QFrame;
        frame->setFrameShape(QFrame::HLine);
        frame->setFrameShadow(QFrame::Sunken);
        return frame;
    };
    m_unit->addItems({tr("Seconds"), tr("Minutes"), tr("Hours")});
    m_interval->setRange(0, longestInterval);
    auto* refresh = new QHBoxLayout;
    refresh->addWidget(m_interval);
    refresh->addWidget(m_unit);
    refresh->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Folder handling:")));
    layout->addWidget(m_emptyFolders);
    layout->addWidget(m_expand);
    layout->addWidget(m_archives);
    layout->addWidget(line());
    layout->addWidget(new QLabel(tr("File handling:")));
    layout->addWidget(m_trash);
    layout->addWidget(m_touch);
    layout->addWidget(m_followLinks);
    layout->addWidget(line());
    auto* label = new QLabel(tr("Automatic &refresh:"));
    label->setBuddy(m_interval);
    layout->addWidget(label);
    layout->addLayout(refresh);
    layout->addStretch();
}

void SyncHandlingTab::load(const SessionRecord& record)
{
    const HandlingSettings handling = folderSettingsOf(record).handling;
    const foldersync::SyncSettings sync = syncSettingsOf(record);
    m_emptyFolders->setChecked(sync.syncEmptyFolders);
    m_expand->setChecked(handling.expandWhenLoading);
    m_archives->setChecked(handling.archives == ArchiveHandling::AsFolders);
    m_trash->setChecked(sync.useTrash);
    m_touch->setChecked(handling.touchLocalFilesAfterUpload);
    m_followLinks->setChecked(handling.followLinks);
    m_interval->setValue(handling.refreshInterval);
    m_unit->setCurrentIndex(static_cast<int>(handling.refreshUnit));
}

void SyncHandlingTab::store(SessionRecord& record) const
{
    FolderSettings settings = folderSettingsOf(record);
    settings.handling.expandWhenLoading = m_expand->isChecked();
    settings.handling.archives = m_archives->isChecked() ? ArchiveHandling::AsFolders : ArchiveHandling::AsFiles;
    settings.handling.touchLocalFilesAfterUpload = m_touch->isChecked();
    settings.handling.followLinks = m_followLinks->isChecked();
    settings.handling.refreshInterval = m_interval->value();
    settings.handling.refreshUnit = static_cast<RefreshUnit>(m_unit->currentIndex());
    storeFolderSettings(settings, record);
    foldersync::SyncSettings sync = syncSettingsOf(record);
    sync.syncEmptyFolders = m_emptyFolders->isChecked();
    sync.useTrash = m_trash->isChecked();
    storeSyncSettings(sync, record);
}

} // namespace

SessionSettingsTab* createSyncHandlingTab(QWidget* parent)
{
    return new SyncHandlingTab(parent);
}

} // namespace chrono_compare

#include "sync_handling_tab.moc"
