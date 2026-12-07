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

#include <QIcon>
#include <QString>

// --- Version ------------------------------------------------------------
// command_icon.h 0.1.21

// --- Version history ----------------------------------------------------
// v0.1.21: Two sets, the one of the theme in use
// v0.0.3: Initial release

namespace chrono_compare {

// The icon with this name, without folder and ending; no name gives no icon. It shows itself in the colors of the theme
// in use, also when the theme changes (D-029).
QIcon artIcon(const QString& name);

} // namespace chrono_compare
