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

#include "frame/session_record.h"

// --- Version ------------------------------------------------------------
// child_session_settings.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

// What a folder session remembers for the file sessions opened from it, kept
// in its childSettings.

// For these files only.
void rememberForTheseFiles(SessionRecord& parent, const SessionRecord& child);
// For every file session of that type.
void rememberForAllFiles(SessionRecord& parent, const SessionRecord& child);

// The child with the settings it starts with: those for its files, else those
// for all files, else the defaults of its type. Settings it brings itself stay.
SessionRecord withChildSettings(const SessionRecord& parent, SessionRecord child, const SessionRecord& defaults);

} // namespace chrono_compare
