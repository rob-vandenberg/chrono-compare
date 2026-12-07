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

#include "frame/memory_session_store.h"

// --- Version ------------------------------------------------------------
// memory_session_store.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

MemorySessionStore::MemorySessionStore(QObject* parent)
    : SessionStore(parent)
{
    m_children.insert(savedRoot(), {});
    m_children.insert(autoSavedRoot(), {});
}

QList<SessionNode> MemorySessionStore::children(const QString& parentId) const
{
    QList<SessionNode> nodes;
    for (const QString& id : m_children.value(parentId)) {
        nodes.append(m_nodes.value(id));
    }
    return nodes;
}

SessionNode MemorySessionStore::node(const QString& id) const
{
    return m_nodes.value(id);
}

SessionRecord MemorySessionStore::defaults(SessionType type) const
{
    SessionRecord record;
    record.type = type;
    return m_defaults.value(type, record);
}

QString MemorySessionStore::insert(const QString& parentId, SessionNode node, bool first)
{
    if (!m_children.contains(parentId)) {
        return {};
    }
    node.id = QStringLiteral("n%1").arg(m_nextId++);
    node.record.storeId = node.id;
    if (node.isFolder) {
        m_children.insert(node.id, {});
    }
    QStringList& siblings = m_children[parentId];
    siblings.insert(first ? 0 : siblings.size(), node.id);
    m_parents.insert(node.id, parentId);
    m_nodes.insert(node.id, node);
    return node.id;
}

QString MemorySessionStore::addFolder(const QString& parentId, const QString& name)
{
    SessionNode node;
    node.isFolder = true;
    node.name = name;
    const QString id = insert(parentId, node, false);
    emit changed();
    return id;
}

QString MemorySessionStore::addSession(const QString& parentId, const SessionRecord& record)
{
    SessionNode node;
    node.record = record;
    const QString id = insert(parentId, node, false);
    emit changed();
    return id;
}

bool MemorySessionStore::isLocked(const QString& id) const
{
    return m_nodes.value(id).record.locked;
}

bool MemorySessionStore::update(const QString& id, const SessionRecord& record)
{
    if (!m_nodes.contains(id) || m_nodes[id].isFolder || isLocked(id)) {
        return false;
    }
    m_nodes[id].record = record;
    m_nodes[id].record.storeId = id;
    emit changed();
    return true;
}

bool MemorySessionStore::rename(const QString& id, const QString& name)
{
    if (!m_nodes.contains(id) || isLocked(id)) {
        return false;
    }
    (m_nodes[id].isFolder ? m_nodes[id].name : m_nodes[id].record.name) = name;
    emit changed();
    return true;
}

bool MemorySessionStore::isInside(const QString& id, const QString& ancestorId) const
{
    for (QString each = id; !each.isEmpty(); each = m_parents.value(each)) {
        if (each == ancestorId) {
            return true;
        }
    }
    return false;
}

bool MemorySessionStore::move(const QString& id, const QString& newParentId)
{
    // A folder cannot go inside itself: everything in it would be lost.
    if (!m_nodes.contains(id) || !m_children.contains(newParentId) || isInside(newParentId, id)) {
        return false;
    }
    m_children[m_parents.value(id)].removeAll(id);
    m_children[newParentId].append(id);
    m_parents[id] = newParentId;
    emit changed();
    return true;
}

void MemorySessionStore::removeTree(const QString& id)
{
    for (const QString& child : m_children.take(id)) {
        removeTree(child);
    }
    m_children[m_parents.take(id)].removeAll(id);
    m_nodes.remove(id);
}

bool MemorySessionStore::remove(const QString& id)
{
    if (!m_nodes.contains(id) || isLocked(id)) {
        return false;
    }
    removeTree(id);
    emit changed();
    return true;
}

bool MemorySessionStore::setLocked(const QString& id, bool locked)
{
    if (!m_nodes.contains(id) || m_nodes[id].isFolder) {
        return false;
    }
    m_nodes[id].record.locked = locked;
    emit changed();
    return true;
}

void MemorySessionStore::setDefaults(SessionType type, const SessionRecord& record)
{
    m_defaults.insert(type, record);
    emit changed();
}

void MemorySessionStore::addAutoSaved(const SessionRecord& record)
{
    const QStringList autoSaved = m_children.value(autoSavedRoot());
    for (const QString& id : autoSaved) {
        const SessionRecord& earlier = m_nodes[id].record;
        if (earlier.type == record.type && earlier.paths == record.paths) {
            removeTree(id);
        }
    }
    SessionNode node;
    node.record = record;
    node.record.locked = false;
    node.record.lastUsed = QDateTime::currentDateTime();
    insert(autoSavedRoot(), node, true);
    emit changed();
}

} // namespace chrono_compare
