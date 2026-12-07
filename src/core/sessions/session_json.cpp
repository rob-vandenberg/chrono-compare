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


#include "sessions/session_json.h"

#include <QJsonArray>

#include <algorithm>

// --- Version ------------------------------------------------------------
// session_json.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const QString typeKey = QStringLiteral("type");
const QString nameKey = QStringLiteral("name");
const QString descriptionKey = QStringLiteral("description");
const QString pathsKey = QStringLiteral("paths");
const QString settingsKey = QStringLiteral("settings");
const QString childSettingsKey = QStringLiteral("child-settings");
const QString lockedKey = QStringLiteral("locked");
const QString lastUsedKey = QStringLiteral("last-used");

QStringList withoutEmptyEnd(QStringList paths)
{
    while (!paths.isEmpty() && paths.last().isEmpty()) {
        paths.removeLast();
    }
    return paths;
}

} // namespace

std::optional<SessionType> sessionTypeFromId(const QString& id)
{
    const QList<SessionType>& types = allSessionTypes();
    const auto found = std::ranges::find_if(types, [&id](SessionType type) { return sessionTypeId(type) == id; });
    return found == types.end() ? std::nullopt : std::optional(*found);
}

QJsonObject sessionToJson(const SessionRecord& record)
{
    QJsonObject object{{typeKey, sessionTypeId(record.type)}};
    if (!record.name.isEmpty()) {
        object.insert(nameKey, record.name);
    }
    if (!record.description.isEmpty()) {
        object.insert(descriptionKey, record.description);
    }
    if (const QStringList paths = withoutEmptyEnd(record.paths); !paths.isEmpty()) {
        object.insert(pathsKey, QJsonArray::fromStringList(paths));
    }
    if (!record.settings.isEmpty()) {
        object.insert(settingsKey, QJsonObject::fromVariantMap(record.settings));
    }
    if (!record.childSettings.isEmpty()) {
        object.insert(childSettingsKey, QJsonObject::fromVariantMap(record.childSettings));
    }
    if (record.locked) {
        object.insert(lockedKey, true);
    }
    if (record.lastUsed.isValid()) {
        object.insert(lastUsedKey, record.lastUsed.toUTC().toString(Qt::ISODateWithMs));
    }
    return object;
}

std::optional<SessionRecord> sessionFromJson(const QJsonObject& object)
{
    const std::optional<SessionType> type = sessionTypeFromId(object.value(typeKey).toString());
    if (!type) {
        return std::nullopt;
    }
    SessionRecord record;
    record.type = *type;
    record.name = object.value(nameKey).toString();
    record.description = object.value(descriptionKey).toString();
    for (const QJsonValue& path : object.value(pathsKey).toArray()) {
        record.paths.append(path.toString());
    }
    record.settings = object.value(settingsKey).toObject().toVariantMap();
    record.childSettings = object.value(childSettingsKey).toObject().toVariantMap();
    record.locked = object.value(lockedKey).toBool();
    if (object.contains(lastUsedKey)) {
        record.lastUsed = QDateTime::fromString(object.value(lastUsedKey).toString(), Qt::ISODateWithMs).toLocalTime();
    }
    return record;
}

bool isSameSession(const SessionRecord& first, const SessionRecord& second)
{
    // As JSON, because a list of texts and the same list read back are not the same QVariant.
    return first.type == second.type && first.description == second.description
        && withoutEmptyEnd(first.paths) == withoutEmptyEnd(second.paths)
        && QJsonObject::fromVariantMap(first.settings) == QJsonObject::fromVariantMap(second.settings)
        && QJsonObject::fromVariantMap(first.childSettings) == QJsonObject::fromVariantMap(second.childSettings);
}

} // namespace chrono_compare
