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

// --- Version ------------------------------------------------------------
// open_externally.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

class QObject;

namespace chrono_compare {

// Opens a file with the application its kind is associated with. Of a file in an archive it is a copy, which is kept
// until the program ends; what the application saves goes into that copy only. When it could not
// be opened, failed is called, on this thread; without one the person is told.
void openWithApplication(const QString& path, QObject* context, const std::function<void()>& failed = {});

} // namespace chrono_compare
