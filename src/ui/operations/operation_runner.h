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

#include "operations/operation_job.h"

#include <QPointer>
#include <QTimer>

class QDialog;
class QWidget;

// --- Version ------------------------------------------------------------
// operation_runner.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

class OperationProgressDialog;

// Runs requests for a view, one after the other, with the progress window and
// the questions. One that ends quickly shows no window.
class OperationRunner : public QObject
{
    Q_OBJECT

public:
    // The windows open above this widget, which owns the runner.
    explicit OperationRunner(QWidget* window);
    ~OperationRunner() override;

    void run(const OperationRequest& request);
    bool isRunning() const { return m_job != nullptr; }
    // Also the requests that wait.
    void cancel();

signals:
    void logged(const chrono_compare::operations::LogEntry& entry);
    // The view refreshes what the result names.
    void finished(const chrono_compare::operations::OperationResult& result);

private:
    void startNext();
    void ask(const Question& question);
    void askAfterError(const FailedItem& item);
    void end(const OperationResult& result);

    QWidget* m_window;
    QList<OperationRequest> m_waiting;
    OperationJob* m_job = nullptr;
    QPointer<OperationProgressDialog> m_progress;
    QPointer<QDialog> m_question;
    QTimer m_showProgress;
};

} // namespace chrono_compare::operations
