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

#include "job_token.h"

#include <QHash>
#include <QObject>

#include <functional>
#include <memory>

// --- Version ------------------------------------------------------------
// background_jobs.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// Runs a few jobs at a time on worker threads and brings their results back to the thread of this object.
// Destroying it cancels the jobs without waiting for them: a network folder may never answer.
class BackgroundJobs : public QObject
{
    Q_OBJECT

public:
    using Delivery = std::function<void()>;
    using Work = std::function<Delivery(const JobToken &)>;

    explicit BackgroundJobs(int limit, QObject *parent = nullptr);
    ~BackgroundJobs() override;

    bool hasRoom() const { return running_.size() < limit_; }
    bool isIdle() const { return running_.isEmpty(); }

    // The work runs on a worker thread; what it returns runs here, unless the job was cancelled before that.
    quint64 start(Work work);
    void cancel(quint64 job);
    void cancelAll();
    void setPaused(bool paused);

private:
    struct Receiver;

    void finish(quint64 job, const Delivery &delivery);

    int limit_;
    bool paused_ = false;
    quint64 last_ = 0;
    QHash<quint64, std::shared_ptr<JobToken>> running_;
    std::shared_ptr<Receiver> receiver_;
};

} // namespace chrono_compare::folders
