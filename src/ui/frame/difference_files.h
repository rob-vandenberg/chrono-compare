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

// --- Version ------------------------------------------------------------
// difference_files.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

class SessionView;

// Put on a folder view that can go through its files with differences: the
// file sessions opened from it ask it for the next pair. What is opened takes
// the place of the view that asks.
class DifferenceFiles
{
public:
    virtual ~DifferenceFiles() = default;

    // `onlyThisFolder`: the pairs of the folder the files of `child` are in.
    virtual bool hasDifferenceFiles(const SessionView& child, bool forward, bool onlyThisFolder) const = 0;
    virtual void openDifferenceFiles(SessionView& child, bool forward, bool onlyThisFolder) = 0;
};

} // namespace chrono_compare
