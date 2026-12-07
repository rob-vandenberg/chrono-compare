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

#include "foldersync/sync_session_record.h"

#include "folders/folder_session_record.h"

// --- Version ------------------------------------------------------------
// sync_session_record.cpp 0.0.21

// --- Version history ----------------------------------------------------
// v0.0.21: Initial release

namespace chrono_compare {

namespace {

const QString syncKey = QStringLiteral("sync");

} // namespace

foldersync::SyncSettings syncSettingsOf(const SessionRecord& record)
{
    return foldersync::SyncSettings::fromJson(QJsonObject::fromVariantMap(record.settings.value(syncKey).toMap()));
}

void storeSyncSettings(const foldersync::SyncSettings& settings, SessionRecord& record)
{
    record.settings.insert(syncKey, settings.toJson().toVariantMap());
}

SessionRecord withSyncDefaults(const SessionRecord& record)
{
    if (!record.settings.isEmpty()) {
        return record;
    }
    SessionRecord result = record;
    folders::FolderSettings settings = folderSettingsOf(record);
    settings.handling.expandWhenLoading = true;
    settings.handling.archives = folders::ArchiveHandling::AsFiles;
    storeFolderSettings(settings, result);
    storeSyncSettings({}, result);
    return result;
}

} // namespace chrono_compare
