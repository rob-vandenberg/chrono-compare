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
#include <QJsonArray>
#include <QJsonObject>

// --- Version ------------------------------------------------------------
// saved_sessions.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

// The saved and auto-saved sessions and the defaults, as a value: what a
// sessions file holds. Every change finds its sessions by their ids, so the
// same change can be made again to a file another running copy has changed.
class SavedSessions
{
public:
    SavedSessions();

    static SavedSessions fromJson(const QJsonObject& object);
    QJsonObject toJson() const;

    QList<SessionNode> children(const QString& parentId) const;
    SessionNode node(const QString& id) const;
    SessionRecord defaults(SessionType type) const;
    bool containsParent(const QString& parentId) const { return m_children.contains(parentId); }
    // A session is, or anything in a folder is.
    bool isLocked(const QString& id) const;
    bool isInside(const QString& id, const QString& ancestorId) const;
    // The node and everything in it.
    QStringList withDescendants(const QString& id) const;

    // The top level takes the place of a parent that is gone.
    void add(const QString& parentId, const SessionNode& node);
    // Saved again when it is gone, because the person asked for it to be kept.
    void update(const QString& id, const SessionRecord& record);
    void rename(const QString& id, const QString& name);
    void move(const QString& id, const QString& newParentId);
    // Takes these away, innermost first, but nothing locked and no folder that still holds something.
    void remove(const QStringList& ids);
    void setLocked(const QString& id, bool locked);
    void setDefaults(SessionType type, const SessionRecord& record);
    void addAutoSaved(const SessionNode& node, int limit);
    void trimAutoSaved(int limit);

private:
    struct Entry
    {
        SessionNode node{};
        QJsonObject unread{}; // a session of a type only a newer version knows: kept, not shown
    };

    void insert(const QString& parentId, const Entry& entry, bool first);
    void removeOne(const QString& id);
    void readInto(const QString& parentId, const QJsonArray& array, int depth);
    QJsonArray toArray(const QString& parentId) const;

    QHash<QString, Entry> m_entries;
    QHash<QString, QString> m_parents;
    QHash<QString, QStringList> m_children; // a key for each folder and root
    QHash<SessionType, SessionRecord> m_defaults;
};

} // namespace chrono_compare
