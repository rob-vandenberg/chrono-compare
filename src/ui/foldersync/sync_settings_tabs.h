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

#include "sessions/session_settings_tabs.h"

// --- Version ------------------------------------------------------------
// sync_settings_tabs.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

// The settings of a Folder Sync: Specs, Sync, Comparison, Handling, Name Filters, Other Filters, Misc.
SessionSettingsTabs* createSyncSettingsTabs(QWidget* parent = nullptr);
inline constexpr int syncComparisonTabIndex = 2;
inline constexpr int syncNameFiltersTabIndex = 4;
inline constexpr int syncOtherFiltersTabIndex = 5;

SessionSettingsTab* createSyncOperationsTab(QWidget* parent = nullptr);
SessionSettingsTab* createSyncHandlingTab(QWidget* parent = nullptr);

} // namespace chrono_compare
