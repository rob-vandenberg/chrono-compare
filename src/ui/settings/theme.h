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

#include <QColor>
#include <QPalette>

// --- Version ------------------------------------------------------------
// theme.h 0.2.34

// --- Version history ----------------------------------------------------
// v0.2.34: The color of menus
// v0.0.9: Initial release

namespace chrono_compare {

enum class Theme { System, Light, Dark };

QString themeName(Theme theme);
Theme themeFromName(const QString& name);

// What the choice comes to now. A system that does not say counts as light.
bool isDark(Theme theme);

// The colors of every window.
QPalette lightPalette();
QPalette darkPalette();

// The background of menus: the dark theme has a color of its own, the light one none (the style's own is used).
QColor menuBackground(Theme theme);

} // namespace chrono_compare
