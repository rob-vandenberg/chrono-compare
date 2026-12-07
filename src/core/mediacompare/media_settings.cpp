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

#include "mediacompare/media_settings.h"

#include <QJsonArray>
#include <QJsonValue>

// --- Version ------------------------------------------------------------
// media_settings.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

const QString descriptionKey = QStringLiteral("description");
const QString unimportantKey = QStringLiteral("unimportantFields");

QString kindOf(const QString& key)
{
    return key.section(QLatin1Char(':'), 0, 0);
}

} // namespace

bool MediaSettings::isImportant(const QString& key) const
{
    return !unimportantFields.contains(key) && !unimportantFields.contains(kindOf(key));
}

void MediaSettings::setImportant(const QString& key, bool important)
{
    unimportantFields.removeAll(key);
    if (important) {
        unimportantFields.removeAll(kindOf(key));
    } else {
        unimportantFields.append(key);
        unimportantFields.sort();
    }
}

QJsonObject MediaSettings::toJson() const
{
    return {{descriptionKey, description}, {unimportantKey, QJsonArray::fromStringList(unimportantFields)}};
}

MediaSettings MediaSettings::fromJson(const QJsonObject& object)
{
    MediaSettings settings;
    settings.description = object.value(descriptionKey).toString();
    const QJsonArray keys = object.value(unimportantKey).toArray();
    for (const QJsonValue& key : keys) {
        if (key.isString()) {
            settings.unimportantFields.append(key.toString());
        }
    }
    return settings;
}

} // namespace chrono_compare
