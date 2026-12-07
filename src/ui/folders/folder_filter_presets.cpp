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

#include "folders/folder_filter_presets.h"

#include <QSettings>
#include <QVariantList>
#include <QVariantMap>

// --- Version ------------------------------------------------------------
// folder_filter_presets.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

constexpr const char* presetsKey = "folder-filter-presets";

} // namespace

QList<FolderFilterPreset> folderFilterPresets(const QSettings& settings)
{
    QList<FolderFilterPreset> presets;
    const QVariantList stored = settings.value(QLatin1String(presetsKey)).toList();
    for (const QVariant& each : stored) {
        const QVariantMap map = each.toMap();
        FolderFilterPreset preset{map.value(QStringLiteral("name")).toString(),
                                  map.value(QStringLiteral("mask")).toString()};
        if (!preset.mask.isEmpty()) {
            presets.append(preset);
        }
    }
    return presets;
}

void addFolderFilterPreset(QSettings& settings, const FolderFilterPreset& preset)
{
    QList<FolderFilterPreset> presets = folderFilterPresets(settings);
    presets.removeIf([&preset](const FolderFilterPreset& each) { return each.name == preset.name; });
    presets.append(preset);
    QVariantList stored;
    for (const FolderFilterPreset& each : std::as_const(presets)) {
        stored.append(QVariantMap{{QStringLiteral("name"), each.name}, {QStringLiteral("mask"), each.mask}});
    }
    settings.setValue(QLatin1String(presetsKey), stored);
}

} // namespace chrono_compare
