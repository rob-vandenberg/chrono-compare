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

#include "sessions/shared_json_file.h"
#include "sessions/workspace.h"

#include <QHash>

#include <vector>

// --- Version ------------------------------------------------------------
// workspace_store.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

// The named workspaces, in workspaces.json of the settings folder.
class WorkspaceStore : public QObject
{
    Q_OBJECT

public:
    explicit WorkspaceStore(const QString& folder, QObject* parent = nullptr);

    bool isLoaded() const { return m_loaded; }
    // In alphabetical order.
    QStringList names() const;
    bool contains(const QString& name) const { return m_workspaces.contains(name); }
    Workspace workspace(const QString& name) const { return m_workspaces.value(name); }

    // Replaces the one of that name, whose shortcut stays.
    void save(const Workspace& workspace);
    // False: there is none of that name, or there is one of the new name.
    bool rename(const QString& name, const QString& newName);
    void remove(const QString& name);
    // Taken from the workspace that has it.
    void setShortcut(const QString& name, const QString& shortcut);

signals:
    void changed();
    void loaded();
    // In words for the person; empty when it works again.
    void problemChanged(const QString& problem);

private:
    using Workspaces = QHash<QString, Workspace>;
    using Change = std::function<void(Workspaces&)>;

    static Workspaces fromJson(const QJsonObject& contents);
    static QJsonObject toJson(QJsonObject contents, const Workspaces& workspaces);
    void make(const Change& change);
    void takeContents(const QJsonObject& contents);

    SharedJsonFile m_file;
    Workspaces m_workspaces;
    std::vector<Change> m_pending; // not in the contents last read
    bool m_loaded = false;
};

} // namespace chrono_compare
