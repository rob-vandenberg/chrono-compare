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

#include <functional>

// --- Version ------------------------------------------------------------
// compare_control.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

// How a running comparison is watched and stopped. Both functions are called
// from the thread that compares; either may be empty.
struct CompareControl
{
    std::function<bool()> isCancelled;
    std::function<void(int percent)> progress;
};

// Thrown inside the engine when the job was cancelled; it never leaves the
// public functions, which return an empty result instead.
struct CompareCancelled
{
};

inline void stopIfCancelled(const CompareControl &control)
{
    if (control.isCancelled && control.isCancelled())
        throw CompareCancelled();
}

inline void reportProgress(const CompareControl &control, int percent)
{
    stopIfCancelled(control);
    if (control.progress)
        control.progress(percent);
}

} // namespace chrono_compare
