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
// picture_strips.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

using PictureCancelled = std::function<bool()>;

// Calls work(first, last) for strips of the rows 0 to rows, several at a time, until it is cancelled. Not for the GUI
// thread. False: cancelled.
bool forEachPictureStrip(int rows, const PictureCancelled& isCancelled,
                         const std::function<void(int first, int last)>& work);

} // namespace chrono_compare
