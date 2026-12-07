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

#include "foldermerge/merge_session_record.h"

// --- Version ------------------------------------------------------------
// merge_session_record.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

namespace {

const QString mergeKey = QStringLiteral("merge");

} // namespace

foldermerge::MergeSettings mergeSettingsOf(const SessionRecord& record)
{
    return foldermerge::MergeSettings::fromJson(QJsonObject::fromVariantMap(record.settings.value(mergeKey).toMap()));
}

void storeMergeSettings(const foldermerge::MergeSettings& settings, SessionRecord& record)
{
    record.settings.insert(mergeKey, settings.toJson().toVariantMap());
}

} // namespace chrono_compare
