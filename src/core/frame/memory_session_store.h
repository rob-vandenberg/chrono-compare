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

#include "frame/session_store.h"

#include <QHash>

// --- Version ------------------------------------------------------------
// memory_session_store.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

// A session store that lasts as long as the program runs.
class MemorySessionStore : public SessionStore
{
    Q_OBJECT

public:
    explicit MemorySessionStore(QObject* parent = nullptr);

    QList<SessionNode> children(const QString& parentId) const override;
    SessionNode node(const QString& id) const override;
    SessionRecord defaults(SessionType type) const override;

    QString addFolder(const QString& parentId, const QString& name) override;
    QString addSession(const QString& parentId, const SessionRecord& record) override;
    bool update(const QString& id, const SessionRecord& record) override;
    bool rename(const QString& id, const QString& name) override;
    bool move(const QString& id, const QString& newParentId) override;
    bool remove(const QString& id) override;
    bool setLocked(const QString& id, bool locked) override;

    void setDefaults(SessionType type, const SessionRecord& record) override;
    void addAutoSaved(const SessionRecord& record) override;

private:
    QString insert(const QString& parentId, SessionNode node, bool first);
    bool isLocked(const QString& id) const;
    bool isInside(const QString& id, const QString& ancestorId) const;
    void removeTree(const QString& id);

    QHash<QString, SessionNode> m_nodes;
    QHash<QString, QString> m_parents;
    QHash<QString, QStringList> m_children; // a key for each folder and root
    QHash<SessionType, SessionRecord> m_defaults;
    int m_nextId = 1;
};

} // namespace chrono_compare
