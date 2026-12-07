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

#include "folders/folder_session_record.h"

#include <QPointer>
#include <QSettings>

// --- Version ------------------------------------------------------------
// folder_settings_tabs.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Tabs of the Session Settings dialog
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

QPointer<QSettings>& presetSettings()
{
    static QPointer<QSettings> settings;
    return settings;
}

} // namespace

void setFolderPresetSettings(QSettings& settings)
{
    presetSettings() = &settings;
}

QSettings* folderPresetSettings()
{
    return presetSettings();
}

void FolderSettingsTab::load(const SessionRecord& record)
{
    loadSettings(folderSettingsOf(record));
}

void FolderSettingsTab::store(SessionRecord& record) const
{
    folders::FolderSettings settings = folderSettingsOf(record);
    storeSettings(settings);
    storeFolderSettings(settings, record);
}

SessionSettingsTabs* createFolderSettingsTabs(QWidget* parent)
{
    return new SessionSettingsTabs({createFolderSpecsTab(), createFolderComparisonTab(), createFolderHandlingTab(),
                                    createFolderNameFiltersTab(), createFolderOtherFiltersTab(),
                                    createFolderMiscTab()},
                                   parent);
}

} // namespace chrono_compare
