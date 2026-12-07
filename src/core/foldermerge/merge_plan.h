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

#include "foldermerge/merge_rules.h"
#include "operations/operation_request.h"

#include <functional>

// --- Version ------------------------------------------------------------
// merge_plan.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare::foldermerge {

struct MergeTotals
{
    quint64 copies = 0; // files
    qint64 bytes = 0;
    quint64 folders = 0; // made
    quint64 deletes = 0; // files and folders
    quint64 automatic = 0;
    quint64 conflicts = 0;
    quint64 uncompared = 0; // left alone, because it could not be compared or read

    bool doesNothing() const { return copies + folders + deletes + automatic == 0; }
};

// Three versions of a file to be put together.
struct AutomaticMerge
{
    QString left;
    QString center;
    QString right;
    operations::Action copy; // of the result; its source is filled in once it is made
};

// What a merge of lines of a comparison puts into the target. It only reads the lines, and holds none of them.
class MergePlan
{
public:
    struct Options
    {
        MergeTarget target = MergeTarget::Other;
        bool ignoreUnimportant = false;
        // Whether a line takes part; one that does not is left alone with all that is in it.
        std::function<bool(const folders::FolderNode&)> takesPart;
        folders::PerSide<QString> baseFolders;
        QString output; // also when it is one of the sides
    };

    explicit MergePlan(Options options);

    // The merge of a line with all that is in it.
    void addMerge(const folders::FolderNode& node);
    // A copy of one side's items to the output, whatever they were compared to be.
    void addCopy(const folders::FolderNode& node, folders::Side from);

    const MergeTotals& totals() const { return m_totals; }
    // In the order they are done. Nothing is replaced without being asked, and nothing that is another by then.
    const QList<operations::Action>& actions() const { return m_actions; }
    const QList<AutomaticMerge>& automaticMerges() const { return m_automatic; }
    // Relative; conflicts, and what could not be compared: the first of them.
    const QStringList& conflicts() const { return m_conflicts; }
    const QStringList& leftAlone() const { return m_leftAlone; }

private:
    bool isUsable(const folders::FolderNode& node) const;
    void leaveAlone(const folders::FolderNode& node);
    void addFileCopy(const folders::FolderNode& node, folders::Side from);
    void addFolder(const folders::FolderNode& node, folders::Side from, qsizetype place);
    operations::Action copyOf(const folders::FolderNode& node, folders::Side from) const;
    QString sourcePath(const folders::FolderNode& node, folders::Side side) const;
    QString targetPath(const folders::FolderNode& node, folders::Side from) const;

    Options m_options;
    MergeTotals m_totals;
    QList<operations::Action> m_actions;
    QList<AutomaticMerge> m_automatic;
    QStringList m_conflicts;
    QStringList m_leftAlone;
};

} // namespace chrono_compare::foldermerge
