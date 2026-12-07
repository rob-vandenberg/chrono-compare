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


#include "sessions/child_session_settings.h"

#include <QDir>

// --- Version ------------------------------------------------------------
// child_session_settings.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const QString filesKey = QStringLiteral("files");
const QString allFilesKey = QStringLiteral("all-files");
const QString typeKey = QStringLiteral("type");
const QString pathsKey = QStringLiteral("paths");
const QString settingsKey = QStringLiteral("settings");

// Relative to the parent's folders, so that they still fit when those move.
QStringList relativePaths(const SessionRecord& parent, const SessionRecord& child)
{
    QStringList paths;
    for (qsizetype index = 0; index < child.paths.size(); ++index) {
        const QString base = parent.paths.value(index);
        const QString& path = child.paths.at(index);
        paths.append(base.isEmpty() || path.isEmpty() ? path : QDir(base).relativeFilePath(path));
    }
    return paths;
}

bool isForFiles(const QVariantMap& entry, SessionType type, const QStringList& paths)
{
    return entry.value(typeKey).toString() == sessionTypeId(type) && entry.value(pathsKey).toStringList() == paths;
}

} // namespace

void rememberForTheseFiles(SessionRecord& parent, const SessionRecord& child)
{
    const QStringList paths = relativePaths(parent, child);
    QVariantList entries = parent.childSettings.value(filesKey).toList();
    entries.removeIf([&](const QVariant& entry) { return isForFiles(entry.toMap(), child.type, paths); });
    entries.append(QVariantMap{{typeKey, sessionTypeId(child.type)}, {pathsKey, paths}, {settingsKey, child.settings}});
    parent.childSettings.insert(filesKey, entries);
}

void rememberForAllFiles(SessionRecord& parent, const SessionRecord& child)
{
    QVariantMap byType = parent.childSettings.value(allFilesKey).toMap();
    byType.insert(sessionTypeId(child.type), child.settings);
    parent.childSettings.insert(allFilesKey, byType);
}

SessionRecord withChildSettings(const SessionRecord& parent, SessionRecord child, const SessionRecord& defaults)
{
    if (!child.settings.isEmpty()) {
        return child;
    }
    const QStringList paths = relativePaths(parent, child);
    const QVariantList entries = parent.childSettings.value(filesKey).toList();
    for (const QVariant& entry : entries) {
        if (isForFiles(entry.toMap(), child.type, paths)) {
            child.settings = entry.toMap().value(settingsKey).toMap();
            return child;
        }
    }
    const QVariantMap byType = parent.childSettings.value(allFilesKey).toMap();
    const auto forAll = byType.constFind(sessionTypeId(child.type));
    child.settings = forAll == byType.constEnd() ? defaults.settings : forAll->toMap();
    return child;
}

} // namespace chrono_compare
