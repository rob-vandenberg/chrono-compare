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

#include "operations/operation_runner.h"

#include "operations/operation_progress_dialog.h"
#include "operations/operation_question_dialogs.h"

#include <QWidget>

#include <utility>

// --- Version ------------------------------------------------------------
// operation_runner.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

constexpr int showProgressAfterMilliseconds = 500;

} // namespace

OperationRunner::OperationRunner(QWidget* window)
    : QObject(window)
    , m_window(window)
{
    m_showProgress.setSingleShot(true);
    m_showProgress.setInterval(showProgressAfterMilliseconds);
    connect(&m_showProgress, &QTimer::timeout, this, [this] {
        if (m_progress && !m_question)
            m_progress->show();
    });
}

OperationRunner::~OperationRunner()
{
    // First the job, so that nothing asks any more.
    delete std::exchange(m_job, nullptr);
    delete m_question;
    delete m_progress;
}

void OperationRunner::run(const OperationRequest& request)
{
    m_waiting.append(request);
    if (!m_job)
        startNext();
}

void OperationRunner::cancel()
{
    m_waiting.clear();
    if (!m_job)
        return;
    m_job->cancel();
    if (m_progress)
        m_progress->showCancelling();
    if (m_question)
        m_question->close();
}

void OperationRunner::startNext()
{
    if (m_waiting.isEmpty())
        return;
    const OperationRequest request = m_waiting.takeFirst();
    m_job = new OperationJob(request, this);
    m_progress = new OperationProgressDialog(request.title, m_window);
    connect(m_progress, &OperationProgressDialog::cancelRequested, this, &OperationRunner::cancel);
    connect(m_job, &OperationJob::progressed, m_progress, [this](const Progress& progress) {
        if (m_job && !m_job->isCancelling())
            m_progress->show(progress);
    });
    connect(m_job, &OperationJob::logged, this, &OperationRunner::logged);
    connect(m_job, &OperationJob::questionAsked, this, &OperationRunner::ask);
    connect(m_job, &OperationJob::errorOccurred, this, &OperationRunner::askAfterError);
    connect(m_job, &OperationJob::finished, this, &OperationRunner::end);
    m_showProgress.start();
    m_job->start();
}

void OperationRunner::ask(const Question& question)
{
    if (!m_job || m_job->isCancelling())
        return;
    // Opened, not executed: a view that closes meanwhile takes the question with it.
    auto* dialog = new OperationQuestionDialog(question, m_progress->isVisible() ? m_progress.data() : m_window);
    m_question = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::finished, this, [this, dialog] {
        m_question.clear();
        m_showProgress.start();
        if (m_job)
            m_job->answer(dialog->answer());
    });
    dialog->open();
}

void OperationRunner::askAfterError(const FailedItem& item)
{
    if (!m_job || m_job->isCancelling())
        return;
    auto* dialog = new OperationErrorDialog(item, m_progress->isVisible() ? m_progress.data() : m_window);
    m_question = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::finished, this, [this, dialog] {
        m_question.clear();
        m_showProgress.start();
        if (m_job)
            m_job->answerError(dialog->answer());
    });
    dialog->open();
}

void OperationRunner::end(const OperationResult& result)
{
    m_showProgress.stop();
    delete m_progress;
    m_job->deleteLater();
    m_job = nullptr;
    emit finished(result);
    if (!m_job)
        startNext();
}

} // namespace chrono_compare::operations
