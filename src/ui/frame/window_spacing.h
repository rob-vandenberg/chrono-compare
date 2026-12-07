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

// --- Version ------------------------------------------------------------
// window_spacing.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the spacing standard for the About and update windows

class QBoxLayout;

namespace chrono_compare {

// The spacing standard, scaled: 12 pixels between the window's edge and
// its content on all four sides, and 24 above the row of buttons, which is the layout's last item. Six between two
// buttons comes from the program's style.
void applySpacingStandard(QBoxLayout* windowLayout);

} // namespace chrono_compare
