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

// --- Version ------------------------------------------------------------
// hex_colors.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

class QPalette;

namespace chrono_compare {

struct HexColors
{
    QColor text{};
    QColor background{};
    QColor addressText{};
    QColor addressBackground{};
    QColor differenceText{};
    QColor differenceBackground{};
    QColor gap{};       // the hatching where the side has no byte
    QColor endOfFile{}; // the hatching beyond the last byte
    QColor selection{};
    QColor cursor{};    // behind the byte at the cursor where the caret itself is not
    QColor breakLine{}; // where cells are left out
    QColor beyond{};    // below the last row
    QColor thumbnailDifference{};
    QColor thumbnailView{};

    // The light or the dark ones, as suits the windows.
    static HexColors forPalette(const QPalette& palette);
};

} // namespace chrono_compare
