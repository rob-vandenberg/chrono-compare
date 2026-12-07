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
// app_setup.h 0.0.19

// --- Version history ----------------------------------------------------
// v0.0.19: The names apart, for a start without windows
// v0.0.1: Initial release

class QIcon;

namespace chrono_compare {

// The names the settings are found by.
void setApplicationNames();

// The look every window shares, set once before the first window (D-009).
void setUpApplication();

QIcon programIcon();

} // namespace chrono_compare
