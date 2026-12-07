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

#include "files/file_error.h"
#include "operations/operation_request.h"

#include <QDateTime>
#include <QFlags>
#include <QList>
#include <QString>

// --- Version ------------------------------------------------------------
// operation_events.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// Why a question is asked.
enum class QuestionReason {
    Newer = 1,    // the file to be replaced is newer
    ReadOnly = 2, // the file to be replaced or deleted is read-only
    Exists = 4,   // a file would be replaced
    NoTrash = 8,  // it can only be deleted for good
};
Q_DECLARE_FLAGS(QuestionReasons, QuestionReason)
Q_DECLARE_OPERATORS_FOR_FLAGS(QuestionReasons)

struct FileFacts
{
    QString path;
    qint64 size = -1; // -1: not known
    QDateTime modified;
};

struct Question
{
    ActionKind action = ActionKind::Copy;
    QuestionReasons reasons;
    FileFacts source; // what is copied, moved or deleted
    FileFacts target; // what would be replaced; without a path when nothing is
    bool isFolder = false;
};

// Cancel ends the whole operation.
enum class Answer { Yes, YesToAll, No, NoToAll, Cancel };

struct FailedItem
{
    ActionKind action = ActionKind::Copy;
    QString path;
    FileError error;
};

enum class ErrorAnswer { Skip, SkipAll, Retry, Abort };

struct Progress
{
    bool isPreparing = true; // counting; the totals are not final
    qint64 filesDone = 0;
    qint64 filesTotal = 0;
    qint64 bytesDone = 0;
    qint64 bytesTotal = 0;
    qint64 fileBytesDone = 0;
    qint64 fileBytesTotal = 0;
    QString current;
};

enum class LogKind { Summary, Detail, Warning };

struct LogEntry
{
    QDateTime time;
    LogKind kind = LogKind::Detail;
    QString text;
};

enum class Outcome {
    Done,
    Skipped, // by the person, or with the folder it lies in
    Failed,
    Kept,    // a folder that still holds something
};

struct ItemResult
{
    ActionKind action = ActionKind::Copy;
    QString source;
    QString target;
    Outcome outcome = Outcome::Done;
    FileError error;
};

struct OperationResult
{
    bool cancelled = false; // what is not in the items was not done
    QList<ItemResult> items;
    QList<LogEntry> log;
    qint64 done = 0;
    qint64 skipped = 0;
    qint64 failed = 0;
    qint64 bytes = 0;
};

// What an operation asks and tells, on the thread it runs on.
class OperationListener
{
public:
    virtual ~OperationListener() = default;

    virtual Answer ask(const Question& question) = 0;
    virtual ErrorAnswer askAfterError(const FailedItem& item) = 0;
    virtual void progressed(const Progress&) {}
    virtual void logged(const LogEntry&) {}
};

} // namespace chrono_compare::operations
