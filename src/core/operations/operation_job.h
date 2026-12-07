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

#include <QObject>

#include <memory>

// --- Version ------------------------------------------------------------
// operation_job.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// Carries out one request on a thread of its own. Its signals arrive on the
// thread of this object. While a question is open the operation waits.
class OperationJob : public QObject
{
    Q_OBJECT

public:
    explicit OperationJob(OperationRequest request, QObject* parent = nullptr);
    // Cancels, and waits a moment for the file being worked on; a disk that
    // does not answer any more is not waited for.
    ~OperationJob() override;

    const OperationRequest& request() const;

    void start();
    void cancel();
    bool isRunning() const { return m_isRunning; }
    bool isCancelling() const;

    void answer(Answer answer);
    void answerError(ErrorAnswer answer);

signals:
    void questionAsked(const chrono_compare::operations::Question& question);
    void errorOccurred(const chrono_compare::operations::FailedItem& item);
    void progressed(const chrono_compare::operations::Progress& progress);
    void logged(const chrono_compare::operations::LogEntry& entry);
    void finished(const chrono_compare::operations::OperationResult& result);

private:
    struct State;
    class Listener;

    std::shared_ptr<State> m_state;
    bool m_isRunning = false;
};

} // namespace chrono_compare::operations
