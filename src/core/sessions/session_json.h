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

#include "frame/session_record.h"

#include <QJsonObject>

#include <optional>

// --- Version ------------------------------------------------------------
// session_json.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

// A session as it stands in the settings files and back. The settings of a
// session type may hold only what JSON holds: texts, numbers, true and false,
// lists and maps.
QJsonObject sessionToJson(const SessionRecord& record);
// Nothing when the type is not one this version knows.
std::optional<SessionRecord> sessionFromJson(const QJsonObject& object);

// The session type of an id as sessionTypeId() gives it.
std::optional<SessionType> sessionTypeFromId(const QString& id);

// True when a save of the one would keep nothing new over the other: the
// paths, the settings and the description are the same.
bool isSameSession(const SessionRecord& first, const SessionRecord& second);

} // namespace chrono_compare
