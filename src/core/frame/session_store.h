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

#include "frame/session_record.h"

#include <QObject>

// --- Version ------------------------------------------------------------
// session_store.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Shared sessions, which are read-only
// v0.0.5: Initial release

namespace chrono_compare {

// One entry of the tree of saved sessions.
struct SessionNode
{
    QString id{};
    bool isFolder = false;
    QString name{};          // of a folder; a session's name is in its record
    SessionRecord record;  // of a session
};

// The saved sessions in their folders, the auto-saved ones, and the defaults
// of new sessions. It never touches a disk while it is asked: an
// implementation keeps all of it in memory and writes on another thread.
class SessionStore : public QObject
{
    Q_OBJECT

public:
    // The roots; every other id is the store's own.
    static QString savedRoot() { return QStringLiteral("saved"); }
    static QString autoSavedRoot() { return QStringLiteral("auto-saved"); }
    // Empty unless a file of shared sessions is used.
    static QString sharedRoot() { return QStringLiteral("shared"); }

    using QObject::QObject;

    // In the order they are shown.
    virtual QList<SessionNode> children(const QString& parentId) const = 0;
    // An empty id in the answer: there is none.
    virtual SessionNode node(const QString& id) const = 0;
    virtual SessionRecord defaults(SessionType type) const = 0;
    // A shared session or folder: nothing about it can be changed here.
    virtual bool isReadOnly(const QString& id) const;

    // Adding answers the new id, or an empty one when the parent does not exist.
    virtual QString addFolder(const QString& parentId, const QString& name) = 0;
    virtual QString addSession(const QString& parentId, const SessionRecord& record) = 0;
    // These answer false when nothing was changed: no such node, or a locked session.
    virtual bool update(const QString& id, const SessionRecord& record) = 0;
    virtual bool rename(const QString& id, const QString& name) = 0;
    virtual bool move(const QString& id, const QString& newParentId) = 0;
    virtual bool remove(const QString& id) = 0;
    virtual bool setLocked(const QString& id, bool locked) = 0;

    virtual void setDefaults(SessionType type, const SessionRecord& record) = 0;
    // Keeps a closed session; the same type and paths replace the earlier one.
    virtual void addAutoSaved(const SessionRecord& record) = 0;

signals:
    void changed();
};

} // namespace chrono_compare
