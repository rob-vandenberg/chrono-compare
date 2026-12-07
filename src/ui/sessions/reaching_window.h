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

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// reaching_window.h 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Initial release
namespace chrono_compare {

// Runs work that waits for a disk or a network outside the thread that draws. When it takes longer than a second, a
// small window says what is waited for. None when the person canceled it; the work then still runs, and the program
// has to end without waiting for it.
std::optional<QString> runWithReachingWindow(const QString& places, const std::function<QString()>& work);

} // namespace chrono_compare
