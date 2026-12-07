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


#include "sessions/workspace_store.h"

#include <QJsonArray>

#include <algorithm>

// --- Version ------------------------------------------------------------
// workspace_store.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const QString workspacesKey = QStringLiteral("workspaces");

} // namespace

WorkspaceStore::WorkspaceStore(const QString& folder, QObject* parent)
    : QObject(parent)
    , m_file(folder + QStringLiteral("/workspaces.json"))
{
    connect(&m_file, &SharedJsonFile::contentsRead, this, &WorkspaceStore::takeContents);
    connect(&m_file, &SharedJsonFile::problemChanged, this, &WorkspaceStore::problemChanged);
}

WorkspaceStore::Workspaces WorkspaceStore::fromJson(const QJsonObject& contents)
{
    Workspaces workspaces;
    const QJsonArray array = contents.value(workspacesKey).toArray();
    for (const QJsonValue& value : array) {
        const Workspace workspace = workspaceFromJson(value.toObject());
        if (!workspace.name.isEmpty()) {
            workspaces.insert(workspace.name, workspace);
        }
    }
    return workspaces;
}

QJsonObject WorkspaceStore::toJson(QJsonObject contents, const Workspaces& workspaces)
{
    QStringList names = workspaces.keys();
    names.sort();
    QJsonArray array;
    for (const QString& name : std::as_const(names)) {
        array.append(workspaceToJson(workspaces.value(name)));
    }
    contents.insert(workspacesKey, array);
    return contents;
}

void WorkspaceStore::make(const Change& change)
{
    change(m_workspaces);
    m_pending.push_back(change);
    m_file.change([change](const QJsonObject& contents) {
        Workspaces workspaces = fromJson(contents);
        change(workspaces);
        return toJson(contents, workspaces);
    });
    emit changed();
}

void WorkspaceStore::takeContents(const QJsonObject& contents)
{
    m_workspaces = fromJson(contents);
    m_pending.erase(m_pending.begin(), m_pending.end() - m_file.pendingCount());
    for (const Change& change : m_pending) {
        change(m_workspaces);
    }
    emit changed();
    if (!m_loaded) {
        m_loaded = true;
        emit loaded();
    }
}

QStringList WorkspaceStore::names() const
{
    QStringList names = m_workspaces.keys();
    std::ranges::sort(names, [](const QString& first, const QString& second) {
        return QString::localeAwareCompare(first, second) < 0;
    });
    return names;
}

void WorkspaceStore::save(const Workspace& workspace)
{
    make([workspace](Workspaces& workspaces) {
        const QString shortcut = workspaces.value(workspace.name).shortcut;
        workspaces.insert(workspace.name, workspace);
        if (!shortcut.isEmpty()) {
            workspaces[workspace.name].shortcut = shortcut;
        }
    });
}

bool WorkspaceStore::rename(const QString& name, const QString& newName)
{
    if (!contains(name) || newName.isEmpty() || contains(newName)) {
        return false;
    }
    make([name, newName](Workspaces& workspaces) {
        // Another copy may have done something with either name meanwhile.
        if (workspaces.contains(name) && !workspaces.contains(newName)) {
            Workspace workspace = workspaces.take(name);
            workspace.name = newName;
            workspaces.insert(newName, workspace);
        }
    });
    return true;
}

void WorkspaceStore::remove(const QString& name)
{
    make([name](Workspaces& workspaces) { workspaces.remove(name); });
}

void WorkspaceStore::setShortcut(const QString& name, const QString& shortcut)
{
    make([name, shortcut](Workspaces& workspaces) {
        if (!workspaces.contains(name)) {
            return;
        }
        for (Workspace& workspace : workspaces) {
            if (!shortcut.isEmpty() && workspace.shortcut == shortcut) {
                workspace.shortcut.clear();
            }
        }
        workspaces[name].shortcut = shortcut;
    });
}

} // namespace chrono_compare
