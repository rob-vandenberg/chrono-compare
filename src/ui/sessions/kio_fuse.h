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

#include <QString>

// --- Version ------------------------------------------------------------
// kio_fuse.h 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Initial release
namespace chrono_compare {

// What became of asking for a path to a network place.
struct PlacePath
{
    enum class Result { Reached, NotInstalled, NotReached };

    Result result = Result::NotReached;
    QString path{};    // when reached
    QString problem{}; // when not, in the system's words
};

// Asks the desktop's own program for network places for a path to this address. Waits for a server, and for the
// person while that program asks for a password; never called on the thread that draws a window.
PlacePath pathThroughKioFuse(const QString& address);

} // namespace chrono_compare
