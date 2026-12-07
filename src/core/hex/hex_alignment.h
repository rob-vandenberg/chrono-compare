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

#include "compare/byte_comparison.h"
#include "hex/hex_content.h"
#include "hex/hex_side.h"

// --- Version ------------------------------------------------------------
// hex_alignment.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

inline qint64 sideStart(const ByteRange& range, HexSide side)
{
    return side == HexSide::Left ? range.leftStart : range.rightStart;
}
inline qint64 sideLength(const ByteRange& range, HexSide side)
{
    return side == HexSide::Left ? range.leftLength : range.rightLength;
}

// Which byte stands next to which: a row of cells, each with a byte of the
// left, of the right or of both.
class HexAlignment
{
public:
    struct Statistics
    {
        qint64 same = 0;
        qint64 different = 0;
        qint64 leftOnly = 0;
        qint64 rightOnly = 0;
        qint64 sections = 0; // runs of cells that are not the same
    };

    HexAlignment() = default;
    explicit HexAlignment(const std::vector<ByteRange>& ranges);
    // Before the bytes are compared: in place, as if they were the same.
    static HexAlignment uncompared(qint64 leftSize, qint64 rightSize);

    const std::vector<ByteRange>& ranges() const { return m_ranges; }
    qint64 cellCount() const { return m_starts.back(); }
    // Of the range with that index; the cell count for the one after the last.
    qint64 cellStart(size_t range) const { return m_starts[range]; }
    // The range of the cell; the number of ranges beyond the last cell.
    size_t rangeAt(qint64 cell) const;
    // How many bytes of the side stand before the cell.
    qint64 offsetAt(HexSide side, qint64 cell) const;
    bool hasByte(HexSide side, qint64 cell) const;
    // The cell of the byte; beyond the last byte the cell after it.
    qint64 cellOf(HexSide side, qint64 offset) const;

    bool hasDifferences() const;
    // The run of different cells at, or the first after, the cell; or the last before it. Empty: none.
    struct Run
    {
        qint64 start = 0;
        qint64 end = 0;
        bool isEmpty() const { return start >= end; }
    };
    Run runAt(qint64 cell) const;
    Run nextRun(qint64 cell) const;
    Run previousRun(qint64 cell) const;
    Statistics statistics() const;

    // Follows an edit without reading a byte: replaced bytes count as different until they are compared.
    void applyEdit(HexSide side, const HexSpans& spans);
    // Puts what was compared anew in the place of the cells from first to last.
    void replaceCells(qint64 first, qint64 last, const std::vector<ByteRange>& ranges);
    void swapSides();

private:
    class Builder;
    void setRanges(std::vector<ByteRange> ranges);

    std::vector<ByteRange> m_ranges;
    std::vector<qint64> m_starts{0};
};

} // namespace chrono_compare
