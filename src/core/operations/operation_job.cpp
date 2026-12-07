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

#include "operations/operation_job.h"

#include "operations/operation_engine.h"

#include <QElapsedTimer>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

// --- Version ------------------------------------------------------------
// operation_job.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

constexpr qint64 progressMilliseconds = 50;
constexpr std::chrono::seconds patience{2};

} // namespace

// Shared with the thread, which may outlive the job.
struct OperationJob::State
{
    OperationRequest request;
    std::stop_source stop;
    std::mutex mutex;
    std::condition_variable changed;
    OperationJob* job = nullptr; // null once the job is gone
    std::optional<Answer> answer;
    std::optional<ErrorAnswer> errorAnswer;
    bool isOver = false;

    // Runs on the thread of the job, if it is still there then.
    template <typename Function>
    void post(Function function)
    {
        const std::lock_guard lock(mutex);
        if (job)
            QMetaObject::invokeMethod(job, [target = job, function = std::move(function)] { function(target); },
                                      Qt::QueuedConnection);
    }

    template <typename Value>
    Value waitFor(std::optional<Value>& given, Value whenStopped)
    {
        std::unique_lock lock(mutex);
        changed.wait(lock, [&] { return given.has_value() || stop.stop_requested(); });
        return stop.stop_requested() ? whenStopped : *given;
    }
};

class OperationJob::Listener : public OperationListener
{
public:
    explicit Listener(State& state) : m_state(state) { m_sinceProgress.start(); }

    Answer ask(const Question& question) override
    {
        forget();
        m_state.post([question](OperationJob* job) { emit job->questionAsked(question); });
        return m_state.waitFor(m_state.answer, Answer::Cancel);
    }

    ErrorAnswer askAfterError(const FailedItem& item) override
    {
        forget();
        m_state.post([item](OperationJob* job) { emit job->errorOccurred(item); });
        return m_state.waitFor(m_state.errorAnswer, ErrorAnswer::Abort);
    }

    void progressed(const Progress& progress) override
    {
        if (m_reported && m_sinceProgress.elapsed() < progressMilliseconds)
            return;
        m_reported = true;
        m_sinceProgress.restart();
        m_state.post([progress](OperationJob* job) { emit job->progressed(progress); });
    }

    void logged(const LogEntry& entry) override
    {
        m_state.post([entry](OperationJob* job) { emit job->logged(entry); });
    }

private:
    // An answer to an earlier question is none to this one.
    void forget()
    {
        const std::lock_guard lock(m_state.mutex);
        m_state.answer.reset();
        m_state.errorAnswer.reset();
    }

    State& m_state;
    QElapsedTimer m_sinceProgress;
    bool m_reported = false;
};

OperationJob::OperationJob(OperationRequest request, QObject* parent)
    : QObject(parent)
    , m_state(std::make_shared<State>())
{
    m_state->request = std::move(request);
    m_state->job = this;
}

OperationJob::~OperationJob()
{
    cancel();
    std::unique_lock lock(m_state->mutex);
    m_state->job = nullptr;
    if (m_isRunning)
        m_state->changed.wait_for(lock, patience, [this] { return m_state->isOver; });
}

const OperationRequest& OperationJob::request() const
{
    return m_state->request;
}

void OperationJob::start()
{
    if (m_isRunning)
        return;
    m_isRunning = true;
    std::thread([state = m_state] {
        Listener listener(*state);
        OperationEngine engine(state->request, listener, state->stop.get_token());
        const OperationResult result = engine.run();
        state->post([result](OperationJob* job) {
            job->m_isRunning = false;
            emit job->finished(result);
        });
        const std::lock_guard lock(state->mutex);
        state->isOver = true;
        state->changed.notify_all();
    }).detach();
}

void OperationJob::cancel()
{
    const std::lock_guard lock(m_state->mutex);
    m_state->stop.request_stop();
    m_state->changed.notify_all();
}

bool OperationJob::isCancelling() const
{
    return m_isRunning && m_state->stop.stop_requested();
}

void OperationJob::answer(Answer answer)
{
    const std::lock_guard lock(m_state->mutex);
    m_state->answer = answer;
    m_state->changed.notify_all();
}

void OperationJob::answerError(ErrorAnswer answer)
{
    const std::lock_guard lock(m_state->mutex);
    m_state->errorAnswer = answer;
    m_state->changed.notify_all();
}

} // namespace chrono_compare::operations
