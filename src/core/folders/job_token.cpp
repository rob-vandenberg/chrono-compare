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

#include "job_token.h"

// --- Version ------------------------------------------------------------
// job_token.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

void JobToken::cancel()
{
    const std::lock_guard lock(mutex_);
    cancelled_ = true;
    changed_.notify_all();
}

void JobToken::setPaused(bool paused)
{
    const std::lock_guard lock(mutex_);
    paused_ = paused;
    changed_.notify_all();
}

bool JobToken::isCancelled() const
{
    const std::lock_guard lock(mutex_);
    return cancelled_;
}

bool JobToken::mayContinue() const
{
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return cancelled_ || !paused_; });
    return !cancelled_;
}

} // namespace chrono_compare::folders
