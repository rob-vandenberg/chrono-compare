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

#include "background_jobs.h"

#include <QThreadPool>

#include <mutex>

// --- Version ------------------------------------------------------------
// background_jobs.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

// Never destroyed: ending the program must not wait for a thread that hangs on a network folder.
QThreadPool *pool()
{
    static QThreadPool *const threads = [] {
        auto *created = new QThreadPool;
        // Jobs wait for the disk or are paused, so there may be many more than there are processors.
        created->setMaxThreadCount(64);
        return created;
    }();
    return threads;
}

} // namespace

struct BackgroundJobs::Receiver
{
    std::mutex mutex;
    BackgroundJobs *jobs = nullptr;
};

BackgroundJobs::BackgroundJobs(int limit, QObject *parent)
    : QObject(parent)
    , limit_(limit)
    , receiver_(std::make_shared<Receiver>())
{
    receiver_->jobs = this;
}

BackgroundJobs::~BackgroundJobs()
{
    cancelAll();
    const std::lock_guard lock(receiver_->mutex);
    receiver_->jobs = nullptr;
}

quint64 BackgroundJobs::start(Work work)
{
    const quint64 job = ++last_;
    auto token = std::make_shared<JobToken>();
    token->setPaused(paused_);
    running_.insert(job, token);
    pool()->start([job, token, work = std::move(work), receiver = receiver_] {
        Delivery delivery = token->isCancelled() ? Delivery() : work(*token);
        const std::lock_guard lock(receiver->mutex);
        BackgroundJobs *jobs = receiver->jobs;
        if (jobs) {
            QMetaObject::invokeMethod(
                jobs, [jobs, job, delivery] { jobs->finish(job, delivery); }, Qt::QueuedConnection);
        }
    });
    return job;
}

void BackgroundJobs::finish(quint64 job, const Delivery &delivery)
{
    // A cancelled job is no longer in the list.
    if (running_.remove(job) && delivery)
        delivery();
}

void BackgroundJobs::cancel(quint64 job)
{
    if (const auto token = running_.take(job))
        token->cancel();
}

void BackgroundJobs::cancelAll()
{
    for (const auto &token : std::as_const(running_))
        token->cancel();
    running_.clear();
}

void BackgroundJobs::setPaused(bool paused)
{
    paused_ = paused;
    for (const auto &token : std::as_const(running_))
        token->setPaused(paused);
}

} // namespace chrono_compare::folders
