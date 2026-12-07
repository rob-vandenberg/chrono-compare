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

#include "frame/dropped_paths.h"
#include "frame/session_record.h"

// --- Version ------------------------------------------------------------
// frame_services.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: A child in the place of another
// v0.0.5: Initial release

class QSettings;

namespace chrono_compare {

class CommandSettings;
class SessionStore;
class SessionView;

enum class SessionOrigin {
    Home,   // started in a Home view, which it replaces
    New,    // a new session of its own
    Child,  // a file session opened from a folder session
    NextChild, // a child that takes the place of the one that asks; its parent stays the same
};

// What a view may ask of the program around it.
class FrameServices
{
public:
    virtual ~FrameServices() = default;

    // Opens a session in a tab or window as the options say; null when its type is not built.
    virtual SessionView* openSession(const SessionRecord& record, SessionOrigin origin, SessionView* requester) = 0;
    virtual SessionStore& sessionStore() = 0;
    // For what a view remembers; in memory, written by Qt when it suits.
    virtual QSettings& settings() = 0;
    virtual CommandSettings& commandSettings() = 0;
    virtual FileSessionTypeChooser fileSessionTypeChooser() const = 0;
};

} // namespace chrono_compare
