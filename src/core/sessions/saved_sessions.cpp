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


#include "sessions/saved_sessions.h"

#include "sessions/session_json.h"

#include <QUuid>

#include <algorithm>

// --- Version ------------------------------------------------------------
// saved_sessions.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const QString idKey = QStringLiteral("id");
const QString folderKey = QStringLiteral("folder");
const QString childrenKey = QStringLiteral("children");
const QString savedKey = QStringLiteral("saved");
const QString autoSavedKey = QStringLiteral("auto-saved");
const QString defaultsKey = QStringLiteral("defaults");

// A file made by hand cannot nest folders deeper than the call stack bears.
constexpr int maximumDepth = 100;

} // namespace

SavedSessions::SavedSessions()
{
    m_children.insert(SessionStore::savedRoot(), {});
    m_children.insert(SessionStore::autoSavedRoot(), {});
}

SavedSessions SavedSessions::fromJson(const QJsonObject& object)
{
    SavedSessions tree;
    tree.readInto(SessionStore::savedRoot(), object.value(savedKey).toArray(), 0);
    tree.readInto(SessionStore::autoSavedRoot(), object.value(autoSavedKey).toArray(), 0);
    for (const QJsonValue& value : object.value(defaultsKey).toArray()) {
        if (const std::optional<SessionRecord> record = sessionFromJson(value.toObject())) {
            tree.m_defaults.insert(record->type, *record);
        }
    }
    return tree;
}

void SavedSessions::readInto(const QString& parentId, const QJsonArray& array, int depth)
{
    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        Entry entry;
        entry.node.id = object.value(idKey).toString();
        if (entry.node.id.isEmpty() || m_children.contains(entry.node.id) || m_entries.contains(entry.node.id)) {
            entry.node.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        }
        const std::optional<SessionRecord> record = sessionFromJson(object);
        if (object.contains(folderKey) && depth < maximumDepth) {
            entry.node.isFolder = true;
            entry.node.name = object.value(folderKey).toString();
        } else if (record) {
            entry.node.record = *record;
        } else {
            entry.unread = object;
        }
        insert(parentId, entry, false);
        if (entry.node.isFolder) {
            readInto(entry.node.id, object.value(childrenKey).toArray(), depth + 1);
        }
    }
}

QJsonArray SavedSessions::toArray(const QString& parentId) const
{
    QJsonArray array;
    for (const QString& id : m_children.value(parentId)) {
        const Entry& entry = *m_entries.constFind(id);
        QJsonObject object = entry.unread;
        if (entry.node.isFolder) {
            object.insert(folderKey, entry.node.name);
            object.insert(childrenKey, toArray(id));
        } else if (entry.unread.isEmpty()) {
            object = sessionToJson(entry.node.record);
        }
        object.insert(idKey, id);
        array.append(object);
    }
    return array;
}

QJsonObject SavedSessions::toJson() const
{
    QJsonArray defaults;
    for (const SessionType type : allSessionTypes()) {
        if (const auto record = m_defaults.constFind(type); record != m_defaults.constEnd()) {
            defaults.append(sessionToJson(*record));
        }
    }
    return {{savedKey, toArray(SessionStore::savedRoot())},
            {autoSavedKey, toArray(SessionStore::autoSavedRoot())},
            {defaultsKey, defaults}};
}

QList<SessionNode> SavedSessions::children(const QString& parentId) const
{
    QList<SessionNode> nodes;
    for (const QString& id : m_children.value(parentId)) {
        const Entry& entry = *m_entries.constFind(id);
        if (entry.unread.isEmpty()) {
            nodes.append(entry.node);
        }
    }
    return nodes;
}

SessionNode SavedSessions::node(const QString& id) const
{
    return m_entries.value(id).node;
}

SessionRecord SavedSessions::defaults(SessionType type) const
{
    SessionRecord record;
    record.type = type;
    return m_defaults.value(type, record);
}

bool SavedSessions::isLocked(const QString& id) const
{
    const QStringList ids = withDescendants(id);
    return std::ranges::any_of(ids, [this](const QString& each) { return m_entries.value(each).node.record.locked; });
}

bool SavedSessions::isInside(const QString& id, const QString& ancestorId) const
{
    for (QString each = id; !each.isEmpty(); each = m_parents.value(each)) {
        if (each == ancestorId) {
            return true;
        }
    }
    return false;
}

QStringList SavedSessions::withDescendants(const QString& id) const
{
    QStringList ids{id};
    for (qsizetype index = 0; index < ids.size(); ++index) {
        ids.append(m_children.value(ids.at(index)));
    }
    return ids;
}

void SavedSessions::insert(const QString& parentId, const Entry& entry, bool first)
{
    const QString parent = m_children.contains(parentId) ? parentId : SessionStore::savedRoot();
    const QString& id = entry.node.id;
    m_entries.insert(id, entry);
    m_entries[id].node.record.storeId = id;
    m_parents.insert(id, parent);
    if (entry.node.isFolder) {
        m_children.insert(id, {});
    }
    QStringList& siblings = m_children[parent];
    siblings.insert(first ? 0 : siblings.size(), id);
}

void SavedSessions::add(const QString& parentId, const SessionNode& node)
{
    insert(parentId, {.node = node}, false);
}

void SavedSessions::update(const QString& id, const SessionRecord& record)
{
    const auto entry = m_entries.find(id);
    if (entry == m_entries.end()) {
        add(SessionStore::savedRoot(), {.id = id, .record = record});
    } else if (!entry->node.isFolder && !entry->node.record.locked) {
        entry->node.record = record;
        entry->node.record.storeId = id;
    }
}

void SavedSessions::rename(const QString& id, const QString& name)
{
    const auto entry = m_entries.find(id);
    if (entry != m_entries.end() && !entry->node.record.locked) {
        (entry->node.isFolder ? entry->node.name : entry->node.record.name) = name;
    }
}

void SavedSessions::move(const QString& id, const QString& newParentId)
{
    // A folder cannot go inside itself: everything in it would be lost.
    if (!m_entries.contains(id) || !m_children.contains(newParentId) || isInside(newParentId, id)) {
        return;
    }
    m_children[m_parents.value(id)].removeAll(id);
    m_children[newParentId].append(id);
    m_parents[id] = newParentId;
}

void SavedSessions::removeOne(const QString& id)
{
    m_children.remove(id);
    m_children[m_parents.take(id)].removeAll(id);
    m_entries.remove(id);
}

void SavedSessions::remove(const QStringList& ids)
{
    for (auto id = ids.crbegin(); id != ids.crend(); ++id) {
        if (m_entries.contains(*id) && !m_entries.value(*id).node.record.locked && m_children.value(*id).isEmpty()) {
            removeOne(*id);
        }
    }
}

void SavedSessions::setLocked(const QString& id, bool locked)
{
    const auto entry = m_entries.find(id);
    if (entry != m_entries.end() && !entry->node.isFolder) {
        entry->node.record.locked = locked;
    }
}

void SavedSessions::setDefaults(SessionType type, const SessionRecord& record)
{
    m_defaults.insert(type, record);
}

void SavedSessions::addAutoSaved(const SessionNode& node, int limit)
{
    const QStringList earlier = m_children.value(SessionStore::autoSavedRoot());
    for (const QString& id : earlier) {
        const Entry& entry = *m_entries.constFind(id);
        if (!entry.node.isFolder && entry.unread.isEmpty() && entry.node.record.type == node.record.type
            && entry.node.record.paths == node.record.paths) {
            removeOne(id);
        }
    }
    insert(SessionStore::autoSavedRoot(), {.node = node}, true);
    trimAutoSaved(limit);
}

void SavedSessions::trimAutoSaved(int limit)
{
    const QStringList ids = m_children.value(SessionStore::autoSavedRoot());
    for (qsizetype index = std::max(limit, 0); index < ids.size(); ++index) {
        // A folder there is the person's own.
        if (!m_entries.value(ids.at(index)).node.isFolder) {
            removeOne(ids.at(index));
        }
    }
}

} // namespace chrono_compare
