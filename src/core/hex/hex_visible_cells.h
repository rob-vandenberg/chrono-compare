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

#include "hex/hex_alignment.h"

// --- Version ------------------------------------------------------------
// hex_visible_cells.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

enum class HexFilter { All, Differences, Same };

// The cells a display filter leaves, numbered from zero. The differences are
// shown with 16 cells around them.
class HexVisibleCells
{
public:
    HexVisibleCells() = default;
    HexVisibleCells(const HexAlignment& alignment, HexFilter filter);

    qint64 count() const { return m_count; }
    qint64 toCell(qint64 visible) const;
    // A cell that is not shown gives the next one that is.
    qint64 fromCell(qint64 cell) const;
    // Cells are left out right before this one.
    bool isBreak(qint64 visible) const;

    struct Run
    {
        qint64 start = 0; // a cell
        qint64 end = 0;
    };
    // The cells of a stretch of visible ones.
    std::vector<Run> runs(qint64 first, qint64 last) const;

private:
    struct Segment
    {
        qint64 cell;
        qint64 length;
        qint64 visible;
    };
    void add(qint64 start, qint64 end);

    std::vector<Segment> m_segments;
    qint64 m_count = 0;
};

} // namespace chrono_compare
