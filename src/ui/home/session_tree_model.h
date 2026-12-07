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

#include <QStandardItemModel>

// --- Version ------------------------------------------------------------
// session_tree_model.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Shared sessions
// v0.0.5: Initial release

namespace chrono_compare {

// The tree of the Home view: New with the defaults of each type, the
// auto-saved sessions by age, and the saved sessions in their folders.
class SessionTreeModel : public QStandardItemModel
{
    Q_OBJECT

public:
    enum class Kind {
        NewGroup,
        Defaults,
        AutoSavedGroup,
        AgeGroup,
        SharedGroup, // the shared sessions and their folders, which cannot be changed
        Folder,
        Session,
    };
    enum Role {
        KindRole = Qt::UserRole + 1,
        IdRole,   // of a folder or session in the store; unique for the other rows too
        TypeRole, // of the defaults
    };

    explicit SessionTreeModel(SessionStore& store, QObject* parent = nullptr);

    void rebuild();

    // Of any model on top of this one.
    static Kind kind(const QModelIndex& index);
    static QString id(const QModelIndex& index);
    // True for a row that holds a session or defaults.
    static bool hasRecord(const QModelIndex& index);
    SessionRecord record(const QModelIndex& index) const;

    QStringList mimeTypes() const override;
    QMimeData* mimeData(const QModelIndexList& indexes) const override;
    Qt::DropActions supportedDropActions() const override { return Qt::MoveAction; }
    bool canDropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column,
                         const QModelIndex& parent) const override;
    bool dropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column,
                      const QModelIndex& parent) override;

private:
    QStandardItem* createItem(Kind kind, const QString& id, const QString& text, const QString& iconName) const;
    QStandardItem* createSessionItem(const SessionNode& node, bool movable) const;
    void addNodes(QStandardItem* parent, const QString& parentId);
    void addAutoSaved(QStandardItem* parent);

    SessionStore& m_store;
};

} // namespace chrono_compare
