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

#include "foldersync/sync_rules.h"
#include "frame/session_record.h"

// --- Version ------------------------------------------------------------
// sync_session_record.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

// What a Folder Sync session keeps in its record besides the folder settings.
foldersync::SyncSettings syncSettingsOf(const SessionRecord& record);
void storeSyncSettings(const foldersync::SyncSettings& settings, SessionRecord& record);

// With the folder settings a new Folder Sync starts with, where the record has none.
SessionRecord withSyncDefaults(const SessionRecord& record);

} // namespace chrono_compare
