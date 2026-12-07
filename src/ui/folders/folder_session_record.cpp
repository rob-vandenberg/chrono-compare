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

// --- Version ------------------------------------------------------------
// folder_session_record.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: The description of the session; Suppress Filters is not kept
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

const QString settingsKey = QStringLiteral("folders");

} // namespace

FolderSettings folderSettingsOf(const SessionRecord& record)
{
    FolderSettings settings =
        FolderSettings::fromJson(QJsonObject::fromVariantMap(record.settings.value(settingsKey).toMap()));
    settings.sides[index(Side::Left)].folder = record.paths.value(0);
    settings.sides[index(Side::Right)].folder = record.paths.value(1);
    settings.description = record.description;
    settings.view.suppressFilters = false; // only ever for the moment
    if (record.type == SessionType::FolderMerge) {
        settings.sides[index(Side::Center)].folder = record.paths.value(2);
        settings.output.folder = record.paths.value(3);
    }
    return settings;
}

void storeFolderSettings(const FolderSettings& settings, SessionRecord& record)
{
    record.paths = {settings.sides[index(Side::Left)].folder, settings.sides[index(Side::Right)].folder};
    if (record.type == SessionType::FolderMerge) {
        record.paths << settings.sides[index(Side::Center)].folder << settings.output.folder;
    }
    record.description = settings.description;
    FolderSettings kept = settings;
    kept.view.suppressFilters = false;
    record.settings.insert(settingsKey, kept.toJson().toVariantMap());
}

} // namespace chrono_compare
