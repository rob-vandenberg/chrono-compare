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

#include "hex/hex_settings.h"

#include <QJsonValue>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_settings.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

const QString leftEditingKey = QStringLiteral("leftEditingDisabled");
const QString rightEditingKey = QStringLiteral("rightEditingDisabled");
const QString descriptionKey = QStringLiteral("description");
const QString leftFormatKey = QStringLiteral("leftFormat");
const QString rightFormatKey = QStringLiteral("rightFormat");
const QString sameFormatKey = QStringLiteral("sameFormat");
const QString alignmentKey = QStringLiteral("alignment");
const QString memoryLimitKey = QStringLiteral("memoryLimit");

constexpr QLatin1StringView alignmentNames[] = {QLatin1StringView("none"), QLatin1StringView("fast"),
                                                QLatin1StringView("complete")};

} // namespace

QJsonObject HexSettings::toJson() const
{
    return {{leftEditingKey, leftEditingDisabled},
            {rightEditingKey, rightEditingDisabled},
            {descriptionKey, description},
            {leftFormatKey, leftFormat},
            {rightFormatKey, rightFormat},
            {sameFormatKey, sameFormat},
            {alignmentKey, QString(alignmentNames[int(alignment)])},
            {memoryLimitKey, memoryLimit}};
}

HexSettings HexSettings::fromJson(const QJsonObject& object)
{
    HexSettings settings;
    settings.leftEditingDisabled = object.value(leftEditingKey).toBool();
    settings.rightEditingDisabled = object.value(rightEditingKey).toBool();
    settings.description = object.value(descriptionKey).toString();
    settings.leftFormat = object.value(leftFormatKey).toString();
    settings.rightFormat = object.value(rightFormatKey).toString();
    settings.sameFormat = object.value(sameFormatKey).toBool(true);
    const auto* name = std::ranges::find(alignmentNames, object.value(alignmentKey).toString());
    if (name != std::end(alignmentNames)) {
        settings.alignment = ByteAlignment(name - std::begin(alignmentNames));
    }
    settings.memoryLimit = std::clamp(object.value(memoryLimitKey).toInt(settings.memoryLimit), 0, 1024);
    return settings;
}

} // namespace chrono_compare
