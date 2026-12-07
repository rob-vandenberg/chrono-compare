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


#include "sessions/workspace.h"

#include "sessions/session_json.h"

#include <QJsonArray>

// --- Version ------------------------------------------------------------
// workspace.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const QString nameKey = QStringLiteral("name");
const QString shortcutKey = QStringLiteral("shortcut");
const QString windowsKey = QStringLiteral("windows");
const QString geometryKey = QStringLiteral("geometry");
const QString currentKey = QStringLiteral("current-tab");
const QString tabsKey = QStringLiteral("tabs");
const QString storeIdKey = QStringLiteral("saved-session");

QJsonObject windowToJson(const WorkspaceWindow& window)
{
    QJsonArray tabs;
    for (const SessionRecord& record : window.tabs) {
        QJsonObject tab = sessionToJson(record);
        if (!record.storeId.isEmpty()) {
            tab.insert(storeIdKey, record.storeId);
        }
        tabs.append(tab);
    }
    return {{geometryKey, QString::fromLatin1(window.geometry.toBase64())},
            {currentKey, window.currentTab},
            {tabsKey, tabs}};
}

WorkspaceWindow windowFromJson(const QJsonObject& object)
{
    WorkspaceWindow window;
    window.geometry = QByteArray::fromBase64(object.value(geometryKey).toString().toLatin1());
    window.currentTab = object.value(currentKey).toInt();
    const QJsonArray tabs = object.value(tabsKey).toArray();
    for (const QJsonValue& tab : tabs) {
        if (std::optional<SessionRecord> record = sessionFromJson(tab.toObject())) {
            record->storeId = tab.toObject().value(storeIdKey).toString();
            window.tabs.append(*record);
        }
    }
    return window;
}

} // namespace

QJsonObject workspaceToJson(const Workspace& workspace)
{
    QJsonArray windows;
    for (const WorkspaceWindow& window : workspace.windows) {
        windows.append(windowToJson(window));
    }
    return {{nameKey, workspace.name}, {shortcutKey, workspace.shortcut}, {windowsKey, windows}};
}

Workspace workspaceFromJson(const QJsonObject& object)
{
    Workspace workspace{.name = object.value(nameKey).toString(), .shortcut = object.value(shortcutKey).toString()};
    const QJsonArray windows = object.value(windowsKey).toArray();
    for (const QJsonValue& window : windows) {
        workspace.windows.append(windowFromJson(window.toObject()));
    }
    return workspace;
}

} // namespace chrono_compare
