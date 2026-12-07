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

#include "home/session_tree_model.h"

#include "frame/command_icon.h"

#include <QMimeData>

#include <algorithm>

// --- Version ------------------------------------------------------------
// session_tree_model.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Shared sessions
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

const QString nodeMimeType = QStringLiteral("application/x-chrono-compare-session-node");

// How the reference's tree orders the types of New.
QList<SessionType> defaultsOrder()
{
    QList<SessionType> types = newSessionTypes();
    types.removeAll(SessionType::TableCompare);
    types.append(SessionType::TableCompare);
    return types;
}

} // namespace

SessionTreeModel::SessionTreeModel(SessionStore& store, QObject* parent)
    : QStandardItemModel(parent)
    , m_store(store)
{
    rebuild();
}

QStandardItem* SessionTreeModel::createItem(Kind kind, const QString& id, const QString& text,
                                            const QString& iconName) const
{
    auto* item = new QStandardItem(artIcon(iconName), text);
    item->setData(static_cast<int>(kind), KindRole);
    item->setData(id, IdRole);
    item->setEditable(false);
    item->setDragEnabled(false);
    item->setDropEnabled(kind == Kind::Folder);
    return item;
}

QStandardItem* SessionTreeModel::createSessionItem(const SessionNode& node, bool movable) const
{
    QStandardItem* item =
        createItem(Kind::Session, node.id, sessionTitle(node.record), sessionTypeIconName(node.record.type));
    item->setToolTip(node.record.paths.join(QLatin1Char('\n')));
    item->setDragEnabled(movable);
    return item;
}

void SessionTreeModel::addNodes(QStandardItem* parent, const QString& parentId)
{
    for (const SessionNode& node : m_store.children(parentId)) {
        if (!node.isFolder) {
            parent->appendRow(createSessionItem(node, !m_store.isReadOnly(node.id)));
            continue;
        }
        const bool readOnly = m_store.isReadOnly(node.id);
        QStandardItem* folder = createItem(readOnly ? Kind::SharedGroup : Kind::Folder, node.id, node.name,
                                           QStringLiteral("session-group"));
        folder->setDragEnabled(!readOnly);
        parent->appendRow(folder);
        addNodes(folder, node.id);
    }
}

void SessionTreeModel::addAutoSaved(QStandardItem* parent)
{
    constexpr int oldest = 7;
    const QDate today = QDate::currentDate();
    QHash<int, QStandardItem*> groups;
    for (const SessionNode& node : m_store.children(SessionStore::autoSavedRoot())) {
        const int age = node.record.lastUsed.isValid()
                          ? static_cast<int>(std::clamp<qint64>(node.record.lastUsed.date().daysTo(today), 0, oldest))
                          : oldest;
        if (!groups.contains(age)) {
            const QString text = age == 0       ? tr("Today")
                               : age == 1       ? tr("Yesterday")
                               : age == oldest  ? tr("More than 6 days ago")
                                                : tr("%1 days ago").arg(age);
            groups.insert(age, createItem(Kind::AgeGroup, QStringLiteral("age-%1").arg(age), text,
                                          QStringLiteral("session-group")));
            parent->appendRow(groups.value(age));
        }
        groups.value(age)->appendRow(createSessionItem(node, true));
    }
}

void SessionTreeModel::rebuild()
{
    clear();
    QStandardItem* newGroup = createItem(Kind::NewGroup, QStringLiteral("new"), tr("New"),
                                         QStringLiteral("session-new"));
    for (const SessionType type : defaultsOrder()) {
        QStandardItem* item = createItem(Kind::Defaults, QStringLiteral("new-") + sessionTypeId(type),
                                         sessionTypeCaption(type), sessionTypeIconName(type));
        item->setData(static_cast<int>(type), TypeRole);
        newGroup->appendRow(item);
    }
    invisibleRootItem()->appendRow(newGroup);
    QStandardItem* autoSaved =
        createItem(Kind::AutoSavedGroup, SessionStore::autoSavedRoot(), tr("Auto-saved"), QStringLiteral("session-group"));
    addAutoSaved(autoSaved);
    invisibleRootItem()->appendRow(autoSaved);
    addNodes(invisibleRootItem(), SessionStore::savedRoot());
    if (!m_store.children(SessionStore::sharedRoot()).isEmpty()) {
        QStandardItem* shared =
            createItem(Kind::SharedGroup, SessionStore::sharedRoot(), tr("Shared"), QStringLiteral("session-group"));
        addNodes(shared, SessionStore::sharedRoot());
        invisibleRootItem()->appendRow(shared);
    }
}

SessionTreeModel::Kind SessionTreeModel::kind(const QModelIndex& index)
{
    return static_cast<Kind>(index.data(KindRole).toInt());
}

QString SessionTreeModel::id(const QModelIndex& index)
{
    return index.data(IdRole).toString();
}

bool SessionTreeModel::hasRecord(const QModelIndex& index)
{
    return index.isValid() && (kind(index) == Kind::Session || kind(index) == Kind::Defaults);
}

SessionRecord SessionTreeModel::record(const QModelIndex& index) const
{
    return kind(index) == Kind::Defaults ? m_store.defaults(static_cast<SessionType>(index.data(TypeRole).toInt()))
                                         : m_store.node(id(index)).record;
}

QStringList SessionTreeModel::mimeTypes() const
{
    return {nodeMimeType};
}

QMimeData* SessionTreeModel::mimeData(const QModelIndexList& indexes) const
{
    auto* data = new QMimeData;
    data->setData(nodeMimeType, indexes.isEmpty() ? QByteArray() : id(indexes.first()).toUtf8());
    return data;
}

bool SessionTreeModel::canDropMimeData(const QMimeData* data, Qt::DropAction, int, int, const QModelIndex& parent) const
{
    // Into a folder, or the top level beside the saved sessions.
    return data->hasFormat(nodeMimeType) && (!parent.isValid() || kind(parent) == Kind::Folder);
}

bool SessionTreeModel::dropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column,
                                    const QModelIndex& parent)
{
    if (canDropMimeData(data, action, row, column, parent)) {
        m_store.move(QString::fromUtf8(data->data(nodeMimeType)),
                     parent.isValid() ? id(parent) : SessionStore::savedRoot());
    }
    // The store's change rebuilds the rows; the view must not remove any itself.
    return false;
}

} // namespace chrono_compare
