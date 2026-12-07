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

#include "picturecompare/picture_settings.h"

#include <QJsonArray>
#include <QJsonValue>

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_settings.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

const QString descriptionKey = QStringLiteral("description");
const QString leftFormatKey = QStringLiteral("leftFormat");
const QString rightFormatKey = QStringLiteral("rightFormat");
const QString sameFormatKey = QStringLiteral("sameFormat");
const QString replacementsKey = QStringLiteral("replacements");
const QString findKey = QStringLiteral("find");
const QString replaceWithKey = QStringLiteral("replaceWith");
const QString sideKey = QStringLiteral("side");
const QString modeKey = QStringLiteral("mode");
const QString toleranceKey = QStringLiteral("tolerance");
const QString blendKey = QStringLiteral("blendPercent");
const QString ignoreKey = QStringLiteral("ignoreUnimportant");
const QString autoScaleKey = QStringLiteral("autoScale");
const QString metadataKey = QStringLiteral("compareMetadata");

constexpr QLatin1StringView modeNames[] = {QLatin1StringView("tolerance"), QLatin1StringView("range"),
                                           QLatin1StringView("blend")};
constexpr QLatin1StringView sideNames[] = {QLatin1StringView("left"), QLatin1StringView("right"),
                                           QLatin1StringView("either")};

constexpr PicturePixel colorOnly = 0x00ffffff;

template <size_t count>
int indexOf(const QLatin1StringView (&names)[count], const QString& name, int standard)
{
    const auto* found = std::ranges::find(names, name);
    return found == std::end(names) ? standard : int(found - std::begin(names));
}

} // namespace

bool PictureReplacement::matches(PicturePixel left, PicturePixel right) const
{
    const auto is = [](PicturePixel pixel, PicturePixel wanted) { return ((pixel ^ wanted) & colorOnly) == 0; };
    return (side != Side::Right && is(left, find) && is(right, replaceWith))
        || (side != Side::Left && is(right, find) && is(left, replaceWith));
}

QJsonObject PictureSettings::toJson() const
{
    QJsonArray items;
    for (const PictureReplacement& item : replacements) {
        items.append(QJsonObject{{findKey, qint64(item.find & colorOnly)},
                                 {replaceWithKey, qint64(item.replaceWith & colorOnly)},
                                 {sideKey, QString(sideNames[int(item.side)])}});
    }
    return {{descriptionKey, description},
            {leftFormatKey, leftFormat},
            {rightFormatKey, rightFormat},
            {sameFormatKey, sameFormat},
            {replacementsKey, items},
            {modeKey, QString(modeNames[int(mode)])},
            {toleranceKey, tolerance},
            {blendKey, blendPercent},
            {ignoreKey, ignoreUnimportant},
            {autoScaleKey, autoScale},
            {metadataKey, compareMetadata}};
}

PictureSettings PictureSettings::fromJson(const QJsonObject& object)
{
    PictureSettings settings;
    settings.description = object.value(descriptionKey).toString();
    settings.leftFormat = object.value(leftFormatKey).toString();
    settings.rightFormat = object.value(rightFormatKey).toString();
    settings.sameFormat = object.value(sameFormatKey).toBool(true);
    const QJsonArray items = object.value(replacementsKey).toArray();
    for (const QJsonValue& value : items) {
        const QJsonObject item = value.toObject();
        const auto color = [&item](const QString& key) { return PicturePixel(item.value(key).toInteger()) & colorOnly; };
        settings.replacements.append({color(findKey), color(replaceWithKey),
                                      PictureReplacement::Side(indexOf(sideNames, item.value(sideKey).toString(), 2))});
    }
    settings.mode = PictureMode(indexOf(modeNames, object.value(modeKey).toString(), 0));
    settings.tolerance = std::clamp(object.value(toleranceKey).toInt(settings.tolerance), 0, 255);
    settings.blendPercent = std::clamp(object.value(blendKey).toInt(settings.blendPercent), 0, 100);
    settings.ignoreUnimportant = object.value(ignoreKey).toBool();
    settings.autoScale = object.value(autoScaleKey).toBool();
    settings.compareMetadata = object.value(metadataKey).toBool(true);
    return settings;
}

} // namespace chrono_compare
