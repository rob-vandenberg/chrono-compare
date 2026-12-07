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

#include "operations/operation_events.h"
#include "operations/operation_plan.h"
#include "operations/item_transfer.h"

#include <QHash>

#include <stop_token>
#include <vector>

#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// operation_engine.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives are made anew once, at the end
// v0.0.13: Refused when a file changed since it was seen
// v0.0.7: Initial release

namespace chrono_compare::operations {

// Carries out a request on the calling thread; OperationJob gives it one.
class OperationEngine
{
public:
    OperationEngine(const OperationRequest& request, OperationListener& listener, std::stop_token stop);

    OperationResult run();

private:
    enum class Permit { Go, Skip, Cancel };

    struct FolderState
    {
        bool usable = false;
        bool made = false;
        struct stat source = {};
    };

    bool stopped() const { return m_stop.stop_requested() || m_result.cancelled; }
    void runStep(std::size_t index);
    void commitPlaces();
    QString containerOf(const Step& step) const;
    void commitFailed(const QString& container, const FileError& error);
    FileError perform(std::size_t index, Outcome& outcome);
    FileError checkVersions(const Step& step) const;
    FileError makeFolderLike(std::size_t index);
    FileError makeArchiveLike(const Step& step);
    void touchAfterUpload(const Step& step);
    FileError finishFolder(const Step& step, Outcome& outcome);
    FileError transfer(const Step& step, Outcome& outcome);
    FileError trash(const Step& step, Outcome& outcome);
    FileError removePermanently(const QString& path);
    FileError rename(const Step& step);
    FileError touchOrPermissions(const Step& step);

    Permit permitTransfer(const Step& step, TransferOptions& options);
    Permit permitDelete(const Step& step);
    Permit ask(Question question);
    ErrorAnswer answerTo(const FailedItem& item);

    void record(const Step& step, Outcome outcome, const FileError& error);
    void log(LogKind kind, const QString& text);
    void report();

    const OperationRequest& m_request;
    OperationListener& m_listener;
    std::stop_token m_stop;
    std::vector<Step> m_steps;
    std::vector<FolderState> m_folders; // of the MakeFolder steps
    QHash<QString, QString> m_aside; // the names that files wait under, and their own
    QuestionReasons m_alwaysYes;
    QuestionReasons m_alwaysNo;
    bool m_skipAllErrors = false;
    qint64 m_bytesBefore = 0;
    Progress m_progress;
    OperationResult m_result;
    // The results that hold only when an archive is made anew, by the archive.
    struct Uncommitted
    {
        qsizetype result = 0;
        bool countsAsFile = false;
    };
    QHash<QString, QList<Uncommitted>> m_uncommitted;
};

} // namespace chrono_compare::operations
