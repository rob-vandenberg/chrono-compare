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

#include "folders/folder_node.h"
#include "foldersync/sync_rules.h"
#include "operations/operation_request.h"

#include <QHash>

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// sync_plan.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Lines to decide on, and what is left alone
// v0.0.13: Initial release

namespace chrono_compare::foldersync {

// What is going to happen inside a folder.
struct SyncMarks
{
    bool copyToRight = false;
    bool copyToLeft = false;
    bool deleteLeft = false;
    bool deleteRight = false;

    bool operator==(const SyncMarks&) const = default;
};

// A line the person has to decide on, with what was seen of it.
struct SyncPrompt
{
    struct Side
    {
        QString path; // also where nothing is there
        QString relativePath;
        bool exists = false;
        qint64 size = 0;
        qint64 modified = 0; // milliseconds since 1970, UTC
        std::optional<operations::ItemVersion> version;
    };

    Side left;
    Side right;
    folders::ItemStatus status = folders::ItemStatus::Unknown;
    bool isFolder = false;
};

// What carries out a decision.
QList<operations::Action> actionsFor(const SyncPrompt& prompt, SyncAction decision);

struct SyncTotals
{
    quint64 copiesToLeft = 0; // files, moves included
    quint64 copiesToRight = 0;
    qint64 bytesToLeft = 0;
    qint64 bytesToRight = 0;
    quint64 deletesLeft = 0;
    quint64 deletesRight = 0;
    quint64 foldersToLeft = 0; // made
    quint64 foldersToRight = 0;
    quint64 foldersDeletedLeft = 0;
    quint64 foldersDeletedRight = 0;
    quint64 prompts = 0;
    quint64 uncompared = 0; // left alone, because it could not be compared or read

    // Nothing to do and nothing to decide.
    bool isEmpty() const { return doesNothing() && prompts == 0; }
    bool doesNothing() const
    {
        return copiesToLeft + copiesToRight + deletesLeft + deletesRight + foldersToLeft + foldersToRight
                   + foldersDeletedLeft + foldersDeletedRight
               == 0;
    }
};

// What a synchronization of lines of a comparison does. It only reads the lines; it belongs to their thread, and holds
// no line once it is made anew.
class SyncPlan
{
public:
    struct Options
    {
        SyncRules rules;
        bool syncEmptyFolders = true;
        bool ignoreUnimportant = false;
        // Whether a line takes part; one that does not is left alone with all that is in it.
        std::function<bool(const folders::FolderNode&)> takesPart;
        // What the person chose for a line; nothing: the rules decide.
        std::function<std::optional<SyncAction>(const folders::FolderNode&)> chosen;
        // Where they are on disk, to make the actions; without them there are only the numbers.
        QString leftFolder;
        QString rightFolder;
    };

    explicit SyncPlan(Options options);

    // A line with all that is in it.
    void add(const folders::FolderNode& node);
    // What is in a folder.
    void addContents(const folders::FolderNode& folder);

    const SyncTotals& totals() const { return m_totals; }
    // Of a file, or of a folder that is only on one side.
    SyncAction actionOf(const folders::FolderNode* node) const { return m_actions.value(node, SyncAction::LeaveAlone); }
    SyncMarks marksOf(const folders::FolderNode* folder) const { return m_marks.value(folder); }

    // In the order they are done. Each one is refused when its file is not any more as it was compared.
    const QList<operations::Action>& actions() const { return m_operations; }
    const QList<SyncPrompt>& prompts() const { return m_prompts; }
    // What is left alone because it could not be compared or read; the first of them.
    const QStringList& leftAlone() const { return m_leftAlone; }

private:
    struct Inside
    {
        SyncMarks marks{};
        bool hasItems = false;
        bool leftIsEmptied = false; // something in it goes away
        bool rightIsEmptied = false;
    };

    void addNode(const folders::FolderNode& node, Inside& inside);
    Inside addChildren(const folders::FolderNode& folder);
    void addFile(const folders::FolderNode& node, Inside& inside);
    void addOrphanFolder(const folders::FolderNode& folder, Inside& inside);
    SyncAction decided(const folders::FolderNode& node) const;
    void addPrompt(const folders::FolderNode& node);
    void leaveAlone(const folders::FolderNode& node);
    SyncPrompt seen(const folders::FolderNode& node) const;
    void addOperation(operations::ActionKind kind, const folders::FolderNode& node, folders::Side from);

    Options m_options;
    SyncTotals m_totals;
    QHash<const folders::FolderNode*, SyncAction> m_actions;
    QHash<const folders::FolderNode*, SyncMarks> m_marks;
    QList<operations::Action> m_operations;
    QList<SyncPrompt> m_prompts;
    QStringList m_leftAlone;
};

// Where a line is on a side, or would be when it is not there.
QByteArray pathOnSide(const folders::FolderNode& node, folders::Side side);

// Whether the name can be worked with: one that is no valid UTF-8 cannot.
bool isUsablePath(const QByteArray& path);

} // namespace chrono_compare::foldersync
