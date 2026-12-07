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
// browse_button.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

class QToolButton;

namespace chrono_compare {

// Gives a button that browses for a folder a menu, with Browse Using Profile in it.
void addProfileMenu(QToolButton* button, const std::function<void()>& browseUsingProfile);

} // namespace chrono_compare
