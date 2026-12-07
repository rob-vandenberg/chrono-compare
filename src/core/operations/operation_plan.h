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

#include "operations/operation_request.h"

#include "files/file_error.h"
#include "operations/disk_item.h"

#include <functional>
#include <stop_token>
#include <vector>

#include <ctime>

// --- Version ------------------------------------------------------------
// operation_plan.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Archives, as folders where the request says so
// v0.0.7: Initial release

namespace chrono_compare::operations {

enum class StepKind {
    MakeFolder,   // the target, like the source
    CopyFile,
    MoveFile,
    FinishFolder, // attributes of a folder made here; after a move the empty source goes
    DeleteFile,
    TrashItem,    // a file, or a folder with everything in it
    RemoveFolder, // an empty one
    ExchangeFiles,
    Rename,
    SetPermissions,
    Touch,
    NewFolder,
    Refuse, // what cannot be done, and why
};

struct Step
{
    StepKind kind = StepKind::CopyFile;
    ActionKind action = ActionKind::Copy;
    QString source;
    QString target;
    qint64 size = 0;
    qsizetype actionIndex = 0;
    qsizetype folderStep = -1; // the MakeFolder this one needs
    bool confirmReplacing = false;
    bool removeSource = false; // FinishFolder
    bool hasReadOnly = false; // TrashItem
    bool isFolder = false;
    timespec time = {}; // Touch; read beforehand, so that two sides can swap their times
    FileError refusal;

    // Folders are not counted as files.
    bool countsAsFile() const
    {
        return kind != StepKind::MakeFolder && kind != StepKind::FinishFolder && kind != StepKind::RemoveFolder;
    }
};

// What happens, item by item, in order.
class OperationPlanner
{
public:
    struct Control
    {
        // Whether to try a folder that could not be read once more.
        std::function<bool(ActionKind action, const FileError& error)> mayRetry;
        std::function<void(const std::vector<Step>& steps, const QString& current)> progressed;
        std::stop_token stop;
    };

    OperationPlanner(const OperationRequest& request, Control control);

    // Ends early when stopped.
    std::vector<Step> plan();

private:
    struct Contents
    {
        QStringList names; // that pass the filter
        bool complete = true; // all of them do, and all could be read
    };

    Step stepFor(StepKind kind, const QString& source, const QString& target) const;
    void refuse(const FileError& error, const QString& source, const QString& target);
    Contents contentsOf(const QString& folder, const QString& relativePath);
    bool isOpenedArchive(bool moves, const DiskItem& item, const QString& source, const QString& target) const;
    void addTransfer(bool moves, const QString& source, const QString& target, const QString& relativePath,
                     qsizetype folderStep, int depth);
    // False when part of it is kept out or could not be read.
    bool addDelete(const QString& path, const QString& relativePath, qint64& size, bool& hasReadOnly);
    void addExchange(const QString& left, const QString& right, const QString& relativePath);
    void addTouch();
    void addRenames(qsizetype first, qsizetype last);

    const OperationRequest& m_request;
    Control m_control;
    const Action* m_action = nullptr;
    qsizetype m_actionIndex = 0;
    std::vector<Step> m_steps;
    std::vector<Step> m_lateSteps; // of folders whose contents are actions of their own
};

} // namespace chrono_compare::operations
