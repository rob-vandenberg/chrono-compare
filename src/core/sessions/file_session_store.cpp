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


#include "sessions/file_session_store.h"

#include <QFile>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QUuid>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// file_session_store.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const QString sharedPrefix = QStringLiteral("shared:");

struct SharedReading
{
    QByteArray bytes{};
    QString problem{};
};

SharedReading readShared(const QString& path)
{
    constexpr qint64 largest = 64 * 1024 * 1024;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {.problem = file.errorString()};
    }
    return {.bytes = file.read(largest)};
}

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace

FileSessionStore::FileSessionStore(const QString& folder, QObject* parent)
    : SessionStore(parent)
    , m_file(folder + QStringLiteral("/sessions.json"))
{
    connect(&m_file, &SharedJsonFile::contentsRead, this, &FileSessionStore::takeContents);
    connect(&m_file, &SharedJsonFile::problemChanged, this, &FileSessionStore::problemChanged);
}

void FileSessionStore::make(const Change& change)
{
    change(m_tree);
    m_pending.push_back(change);
    m_file.change([change](const QJsonObject& contents) {
        SavedSessions tree = SavedSessions::fromJson(contents);
        change(tree);
        QJsonObject changed = contents;
        const QJsonObject written = tree.toJson();
        for (auto part = written.begin(); part != written.end(); ++part) {
            changed.insert(part.key(), part.value());
        }
        return changed;
    });
    emit changed();
}

void FileSessionStore::takeContents(const QJsonObject& contents)
{
    m_tree = SavedSessions::fromJson(contents);
    m_pending.erase(m_pending.begin(), m_pending.end() - m_file.pendingCount());
    for (const Change& change : m_pending) {
        change(m_tree);
    }
    emit changed();
    if (!m_loaded) {
        m_loaded = true;
        emit loaded();
    }
}

void FileSessionStore::setAutoSavedLimit(int limit)
{
    if (limit == m_autoSavedLimit) {
        return;
    }
    m_autoSavedLimit = limit;
    make([limit](SavedSessions& tree) { tree.trimAutoSaved(limit); });
}

void FileSessionStore::setSharedFile(const QString& path)
{
    if (path == m_sharedFile) {
        return;
    }
    m_sharedFile = path;
    m_shared = {};
    emit changed();
    if (path.isEmpty()) {
        return;
    }
    auto* watcher = new QFutureWatcher<SharedReading>(this);
    connect(watcher, &QFutureWatcher<SharedReading>::finished, this, [this, watcher, path] {
        if (path == m_sharedFile) {
            takeShared(watcher->result().bytes, watcher->result().problem);
        }
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run(readShared, path));
}

void FileSessionStore::takeShared(const QByteArray& bytes, const QString& problem)
{
    const QJsonDocument document = QJsonDocument::fromJson(bytes);
    if (!problem.isEmpty() || !document.isObject()) {
        emit problemChanged(tr("The shared sessions file %1 cannot be read: %2")
                                .arg(m_sharedFile, problem.isEmpty() ? tr("it is not a sessions file.") : problem));
        return;
    }
    m_shared = SavedSessions::fromJson(document.object());
    emit changed();
}

bool FileSessionStore::isReadOnly(const QString& id) const
{
    return id == sharedRoot() || id.startsWith(sharedPrefix);
}

QList<SessionNode> FileSessionStore::children(const QString& parentId) const
{
    if (!isReadOnly(parentId)) {
        return m_tree.children(parentId);
    }
    const QString id = parentId == sharedRoot() ? savedRoot() : parentId.mid(sharedPrefix.size());
    QList<SessionNode> nodes = m_shared.children(id);
    for (SessionNode& node : nodes) {
        node = this->node(sharedPrefix + node.id);
    }
    return nodes;
}

SessionNode FileSessionStore::node(const QString& id) const
{
    if (!isReadOnly(id)) {
        return m_tree.node(id);
    }
    SessionNode node = m_shared.node(id.mid(sharedPrefix.size()));
    if (!node.id.isEmpty()) {
        node.id = id;
        node.record.storeId = id;
        node.record.locked = true;
    }
    return node;
}

SessionRecord FileSessionStore::defaults(SessionType type) const
{
    return m_tree.defaults(type);
}

QString FileSessionStore::addFolder(const QString& parentId, const QString& name)
{
    if (!m_tree.containsParent(parentId)) {
        return {};
    }
    const SessionNode node{.id = newId(), .isFolder = true, .name = name, .record = {}};
    make([parentId, node](SavedSessions& tree) { tree.add(parentId, node); });
    return node.id;
}

QString FileSessionStore::addSession(const QString& parentId, const SessionRecord& record)
{
    if (!m_tree.containsParent(parentId)) {
        return {};
    }
    const SessionNode node{.id = newId(), .record = record};
    make([parentId, node](SavedSessions& tree) { tree.add(parentId, node); });
    return node.id;
}

bool FileSessionStore::update(const QString& id, const SessionRecord& record)
{
    const SessionNode node = m_tree.node(id);
    if (node.id.isEmpty() || node.isFolder || node.record.locked) {
        return false;
    }
    make([id, record](SavedSessions& tree) { tree.update(id, record); });
    return true;
}

bool FileSessionStore::rename(const QString& id, const QString& name)
{
    const SessionNode node = m_tree.node(id);
    if (node.id.isEmpty() || node.record.locked) {
        return false;
    }
    make([id, name](SavedSessions& tree) { tree.rename(id, name); });
    return true;
}

bool FileSessionStore::move(const QString& id, const QString& newParentId)
{
    if (m_tree.node(id).id.isEmpty() || !m_tree.containsParent(newParentId) || m_tree.isInside(newParentId, id)) {
        return false;
    }
    make([id, newParentId](SavedSessions& tree) { tree.move(id, newParentId); });
    return true;
}

bool FileSessionStore::remove(const QString& id)
{
    if (m_tree.node(id).id.isEmpty() || m_tree.isLocked(id)) {
        return false;
    }
    // These and no others: what another copy puts into the folder meanwhile stays.
    const QStringList ids = m_tree.withDescendants(id);
    make([ids](SavedSessions& tree) { tree.remove(ids); });
    return true;
}

bool FileSessionStore::setLocked(const QString& id, bool locked)
{
    const SessionNode node = m_tree.node(id);
    if (node.id.isEmpty() || node.isFolder) {
        return false;
    }
    make([id, locked](SavedSessions& tree) { tree.setLocked(id, locked); });
    return true;
}

void FileSessionStore::setDefaults(SessionType type, const SessionRecord& record)
{
    SessionRecord kept;
    kept.type = type;
    kept.settings = record.settings;
    make([type, kept](SavedSessions& tree) { tree.setDefaults(type, kept); });
}

void FileSessionStore::addAutoSaved(const SessionRecord& record)
{
    if (m_autoSavedLimit <= 0) {
        return;
    }
    SessionNode node{.id = newId(), .record = record};
    node.record.locked = false;
    node.record.lastUsed = QDateTime::currentDateTime();
    make([node, limit = m_autoSavedLimit](SavedSessions& tree) { tree.addAutoSaved(node, limit); });
}

} // namespace chrono_compare
