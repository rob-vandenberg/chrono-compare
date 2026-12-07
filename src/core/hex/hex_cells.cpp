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

#include "hex/hex_cells.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_cells.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

std::vector<HexCell> hexCells(const HexAlignment& alignment, const HexVisibleCells& visible, const HexContent& content,
                              HexSide side, qint64 first, qint64 last)
{
    std::vector<HexCell> cells;
    cells.reserve(size_t(std::max<qint64>(0, last - first)));
    for (const HexVisibleCells::Run& run : visible.runs(first, last)) {
        qint64 cell = run.start;
        for (size_t index = alignment.rangeAt(cell); cell < run.end && index < alignment.ranges().size(); ++index) {
            const ByteRange& range = alignment.ranges()[index];
            const qint64 inRange = cell - alignment.cellStart(index);
            const qint64 count = std::min(run.end, alignment.cellStart(index + 1)) - cell;
            const qint64 bytes = std::clamp<qint64>(sideLength(range, side) - inRange, 0, count);
            const qint64 start = sideStart(range, side) + inRange;
            QByteArray known(bytes, Qt::Uninitialized);
            const bool isKnown = bytes > 0 && content.tryRead(start, known.data(), bytes);
            for (qint64 i = 0; i < count; ++i) {
                HexCell shown;
                shown.kind = range.kind;
                if (i < bytes) {
                    shown.offset = start + i;
                    shown.isKnown = isKnown;
                    shown.byte = isKnown ? uchar(known.at(i)) : 0;
                } else {
                    shown.isAfterEnd = sideStart(range, side) + sideLength(range, side) >= content.size();
                }
                cells.push_back(shown);
            }
            cell += count;
        }
    }
    return cells;
}

} // namespace chrono_compare
