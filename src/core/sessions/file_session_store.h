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
#include "sessions/saved_sessions.h"
#include "sessions/shared_json_file.h"

#include <functional>
#include <vector>

// --- Version ------------------------------------------------------------
// file_session_store.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

// The sessions in sessions.json of the settings folder, and the shared ones
// of a file somebody else keeps, which are only read.
class FileSessionStore : public SessionStore
{
    Q_OBJECT

public:
    explicit FileSessionStore(const QString& folder, QObject* parent = nullptr);

    // The oldest go when there are more; 0 keeps none.
    void setAutoSavedLimit(int limit);
    // A file in the form of sessions.json; empty: none. Read on another thread.
    void setSharedFile(const QString& path);
    // True once the file was read for the first time.
    bool isLoaded() const { return m_loaded; }

    QList<SessionNode> children(const QString& parentId) const override;
    SessionNode node(const QString& id) const override;
    SessionRecord defaults(SessionType type) const override;
    bool isReadOnly(const QString& id) const override;

    QString addFolder(const QString& parentId, const QString& name) override;
    QString addSession(const QString& parentId, const SessionRecord& record) override;
    bool update(const QString& id, const SessionRecord& record) override;
    bool rename(const QString& id, const QString& name) override;
    bool move(const QString& id, const QString& newParentId) override;
    bool remove(const QString& id) override;
    bool setLocked(const QString& id, bool locked) override;

    void setDefaults(SessionType type, const SessionRecord& record) override;
    void addAutoSaved(const SessionRecord& record) override;

signals:
    void loaded();
    // In words for the person; empty when it works again.
    void problemChanged(const QString& problem);

private:
    using Change = std::function<void(SavedSessions&)>;

    void make(const Change& change);
    void takeContents(const QJsonObject& contents);
    void takeShared(const QByteArray& bytes, const QString& problem);

    SharedJsonFile m_file;
    SavedSessions m_tree;
    std::vector<Change> m_pending; // not in the contents last read
    SavedSessions m_shared;
    QString m_sharedFile;
    int m_autoSavedLimit = 100;
    bool m_loaded = false;
};

} // namespace chrono_compare
