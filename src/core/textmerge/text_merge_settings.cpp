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

#include "textmerge/text_merge_settings.h"

// --- Version ------------------------------------------------------------
// text_merge_settings.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

namespace {

const QString centerEncodingKey = QStringLiteral("center-encoding");
const QString onlyDifferentKey = QStringLiteral("only-different-change-lines");
const QString distanceKey = QStringLiteral("conflict-distance");

} // namespace

TextMergeSettings TextMergeSettings::fromMap(const QVariantMap& map)
{
    TextMergeSettings settings;
    settings.text = TextSessionSettings::fromMap(map);
    settings.centerEncoding = map.value(centerEncodingKey).toString();
    settings.onlyDifferentChangeLines = map.value(onlyDifferentKey, settings.onlyDifferentChangeLines).toBool();
    settings.conflictDistance = std::max(0, map.value(distanceKey, settings.conflictDistance).toInt());
    return settings;
}

void TextMergeSettings::store(QVariantMap& map) const
{
    text.store(map);
    map.insert(centerEncodingKey, centerEncoding);
    map.insert(onlyDifferentKey, onlyDifferentChangeLines);
    map.insert(distanceKey, conflictDistance);
}

} // namespace chrono_compare
