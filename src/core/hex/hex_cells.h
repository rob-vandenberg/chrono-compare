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

#include "hex/hex_visible_cells.h"

// --- Version ------------------------------------------------------------
// hex_cells.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// What one side shows in one cell.
struct HexCell
{
    qint64 offset = -1; // of its byte; -1: it has none
    ByteRangeKind kind = ByteRangeKind::Same;
    bool isAfterEnd = false; // beyond the last byte of the side
    bool isKnown = false;    // the byte could be had from memory
    uchar byte = 0;
};

// The visible cells from first to last, with the bytes that are in memory.
std::vector<HexCell> hexCells(const HexAlignment& alignment, const HexVisibleCells& visible, const HexContent& content,
                              HexSide side, qint64 first, qint64 last);

} // namespace chrono_compare
