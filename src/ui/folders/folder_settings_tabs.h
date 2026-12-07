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

#pragma once

#include "folders/folder_settings.h"
#include "sessions/session_settings_tabs.h"

#include <QList>

// --- Version ------------------------------------------------------------
// folder_settings_tabs.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Misc without alignment overrides
// v0.0.13: Tabs of the Session Settings dialog
// v0.0.10: Initial release

class QSettings;

namespace chrono_compare {

// One tab of the settings of a folder session.
class FolderSettingsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    using SessionSettingsTab::SessionSettingsTab;

    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

protected:
    virtual void loadSettings(const folders::FolderSettings& settings) = 0;
    // Changes only what the tab shows.
    virtual void storeSettings(folders::FolderSettings& settings) const = 0;
};

// The settings of a Folder Compare: Specs, Comparison, Handling, Name Filters, Other Filters, Misc.
SessionSettingsTabs* createFolderSettingsTabs(QWidget* parent = nullptr);

// Where the presets of the name filters are kept; without it there are none.
void setFolderPresetSettings(QSettings& settings);
QSettings* folderPresetSettings();

// The single tabs, for the other folder sessions.
FolderSettingsTab* createFolderSpecsTab(QWidget* parent = nullptr);
FolderSettingsTab* createFolderComparisonTab(QWidget* parent = nullptr);
FolderSettingsTab* createFolderHandlingTab(QWidget* parent = nullptr);
FolderSettingsTab* createFolderNameFiltersTab(QWidget* parent = nullptr);
FolderSettingsTab* createFolderOtherFiltersTab(QWidget* parent = nullptr);
FolderSettingsTab* createFolderMiscTab(QWidget* parent = nullptr, bool withAlignment = true);

// The place of the Name Filters and Other Filters tabs in the list.
inline constexpr int folderNameFiltersTabIndex = 3;
inline constexpr int folderOtherFiltersTabIndex = 4;

} // namespace chrono_compare
