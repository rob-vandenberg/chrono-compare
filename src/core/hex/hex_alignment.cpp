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

#include "hex/hex_alignment.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_alignment.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

qint64 cellsOf(const ByteRange& range)
{
    return std::max(range.leftLength, range.rightLength);
}

ByteRangeKind onlyOn(HexSide side)
{
    return side == HexSide::Left ? ByteRangeKind::LeftOnly : ByteRangeKind::RightOnly;
}

} // namespace

// Adds ranges one after the other; like ones become one.
class HexAlignment::Builder
{
public:
    void add(ByteRangeKind kind, qint64 left, qint64 right)
    {
        if (left + right == 0) {
            return;
        }
        if (!ranges.empty() && ranges.back().kind == kind) {
            ranges.back().leftLength += left;
            ranges.back().rightLength += right;
        } else {
            ranges.push_back({m_left, left, m_right, right, kind});
        }
        m_left += left;
        m_right += right;
    }
    // Cells of the range, from the cell with that number in it.
    void addPart(const ByteRange& range, qint64 from, qint64 count)
    {
        const auto part = [&](qint64 length) { return std::clamp<qint64>(length - from, 0, count); };
        add(range.kind, part(range.leftLength), part(range.rightLength));
    }
    // With the side's bytes first.
    void addSided(ByteRangeKind kind, HexSide side, qint64 own, qint64 other)
    {
        add(kind, side == HexSide::Left ? own : other, side == HexSide::Left ? other : own);
    }

    std::vector<ByteRange> ranges;

private:
    qint64 m_left = 0;
    qint64 m_right = 0;
};

HexAlignment::HexAlignment(const std::vector<ByteRange>& ranges)
{
    setRanges(ranges);
}

HexAlignment HexAlignment::uncompared(qint64 leftSize, qint64 rightSize)
{
    Builder builder;
    const qint64 common = std::min(leftSize, rightSize);
    builder.add(ByteRangeKind::Same, common, common);
    builder.add(ByteRangeKind::LeftOnly, leftSize - common, 0);
    builder.add(ByteRangeKind::RightOnly, 0, rightSize - common);
    return HexAlignment(builder.ranges);
}

void HexAlignment::setRanges(std::vector<ByteRange> ranges)
{
    m_ranges = std::move(ranges);
    m_starts.clear();
    m_starts.reserve(m_ranges.size() + 1);
    qint64 start = 0;
    for (const ByteRange& range : m_ranges) {
        m_starts.push_back(start);
        start += cellsOf(range);
    }
    m_starts.push_back(start);
}

size_t HexAlignment::rangeAt(qint64 cell) const
{
    if (cell >= cellCount()) {
        return m_ranges.size();
    }
    const auto after = std::upper_bound(m_starts.begin(), m_starts.end(), std::max<qint64>(0, cell));
    return size_t(after - m_starts.begin()) - 1;
}

qint64 HexAlignment::offsetAt(HexSide side, qint64 cell) const
{
    const size_t index = rangeAt(cell);
    if (index == m_ranges.size()) {
        return m_ranges.empty() ? 0 : sideStart(m_ranges.back(), side) + sideLength(m_ranges.back(), side);
    }
    const ByteRange& range = m_ranges[index];
    return sideStart(range, side) + std::clamp<qint64>(cell - m_starts[index], 0, sideLength(range, side));
}

bool HexAlignment::hasByte(HexSide side, qint64 cell) const
{
    const size_t index = rangeAt(cell);
    return cell >= 0 && index < m_ranges.size() && cell - m_starts[index] < sideLength(m_ranges[index], side);
}

qint64 HexAlignment::cellOf(HexSide side, qint64 offset) const
{
    const auto after =
        std::upper_bound(m_ranges.begin(), m_ranges.end(), offset,
                         [side](qint64 value, const ByteRange& range) { return value < sideStart(range, side); });
    if (after == m_ranges.begin()) {
        return 0;
    }
    const auto index = size_t(after - m_ranges.begin()) - 1;
    const ByteRange& range = m_ranges[index];
    return m_starts[index] + std::min(offset - sideStart(range, side), sideLength(range, side));
}

bool HexAlignment::hasDifferences() const
{
    return std::ranges::any_of(m_ranges, [](const ByteRange& range) { return range.kind != ByteRangeKind::Same; });
}

HexAlignment::Run HexAlignment::runAt(qint64 cell) const
{
    size_t first = rangeAt(cell);
    if (first == m_ranges.size() || m_ranges[first].kind == ByteRangeKind::Same) {
        return {};
    }
    size_t last = first;
    while (first > 0 && m_ranges[first - 1].kind != ByteRangeKind::Same) {
        --first;
    }
    while (last + 1 < m_ranges.size() && m_ranges[last + 1].kind != ByteRangeKind::Same) {
        ++last;
    }
    return {m_starts[first], m_starts[last + 1]};
}

HexAlignment::Run HexAlignment::nextRun(qint64 cell) const
{
    const Run current = runAt(cell);
    for (size_t index = rangeAt(current.isEmpty() ? cell : current.end); index < m_ranges.size(); ++index) {
        if (m_ranges[index].kind != ByteRangeKind::Same) {
            return runAt(m_starts[index]);
        }
    }
    return {};
}

HexAlignment::Run HexAlignment::previousRun(qint64 cell) const
{
    const Run current = runAt(cell);
    for (size_t index = rangeAt(current.isEmpty() ? cell : current.start); index-- > 0;) {
        if (m_ranges[index].kind != ByteRangeKind::Same) {
            return runAt(m_starts[index]);
        }
    }
    return {};
}

HexAlignment::Statistics HexAlignment::statistics() const
{
    Statistics result;
    bool inSection = false;
    for (const ByteRange& range : m_ranges) {
        switch (range.kind) {
        case ByteRangeKind::Same:
            result.same += range.leftLength;
            break;
        case ByteRangeKind::Different:
            result.different += range.leftLength;
            break;
        case ByteRangeKind::LeftOnly:
            result.leftOnly += range.leftLength;
            break;
        case ByteRangeKind::RightOnly:
            result.rightOnly += range.rightLength;
            break;
        }
        const bool differs = range.kind != ByteRangeKind::Same;
        result.sections += differs && !inSection ? 1 : 0;
        inSection = differs;
    }
    return result;
}

void HexAlignment::applyEdit(HexSide side, const HexSpans& spans)
{
    const HexSide other = otherSide(side);
    Builder builder;
    size_t index = 0;
    qint64 inRange = 0; // cells of the range that are done
    qint64 done = 0;    // bytes of the side that are done
    // Passes this many of the side's bytes; what stands between them goes along.
    const auto pass = [&](qint64 bytes, const auto& take) {
        while (bytes > 0 && index < m_ranges.size()) {
            const ByteRange& range = m_ranges[index];
            const bool isOwn = sideLength(range, side) > 0;
            const qint64 left = cellsOf(range) - inRange;
            const qint64 count = isOwn ? std::min(left, bytes) : left;
            take(range, inRange, count);
            bytes -= isOwn ? count : 0;
            inRange += count;
            if (inRange == cellsOf(range)) {
                ++index;
                inRange = 0;
            }
        }
    };
    const auto keep = [&builder](const ByteRange& range, qint64 from, qint64 count) {
        builder.addPart(range, from, count);
    };
    for (const HexSpan& span : spans) {
        pass(span.offset - done, keep);
        qint64 partners = 0;
        pass(span.removed, [&](const ByteRange& range, qint64 from, qint64 count) {
            partners += std::clamp<qint64>(sideLength(range, other) - from, 0, count);
        });
        done = span.offset + span.removed;
        const qint64 inserted = piecesLength(span.inserted);
        const qint64 paired = std::min(inserted, partners);
        builder.addSided(ByteRangeKind::Different, side, paired, paired);
        builder.addSided(onlyOn(side), side, inserted - paired, 0);
        builder.addSided(onlyOn(other), side, 0, partners - paired);
    }
    for (; index < m_ranges.size(); ++index, inRange = 0) {
        builder.addPart(m_ranges[index], inRange, cellsOf(m_ranges[index]) - inRange);
    }
    setRanges(std::move(builder.ranges));
}

void HexAlignment::replaceCells(qint64 first, qint64 last, const std::vector<ByteRange>& ranges)
{
    Builder builder;
    const auto addCells = [&](qint64 from, qint64 to) {
        for (size_t index = rangeAt(from); from < to && index < m_ranges.size(); ++index) {
            const qint64 end = std::min(to, m_starts[index + 1]);
            builder.addPart(m_ranges[index], from - m_starts[index], end - from);
            from = end;
        }
    };
    addCells(0, first);
    for (const ByteRange& range : ranges) {
        builder.add(range.kind, range.leftLength, range.rightLength);
    }
    addCells(last, cellCount());
    setRanges(std::move(builder.ranges));
}

void HexAlignment::swapSides()
{
    for (ByteRange& range : m_ranges) {
        std::swap(range.leftStart, range.rightStart);
        std::swap(range.leftLength, range.rightLength);
        if (range.kind == ByteRangeKind::LeftOnly) {
            range.kind = ByteRangeKind::RightOnly;
        } else if (range.kind == ByteRangeKind::RightOnly) {
            range.kind = ByteRangeKind::LeftOnly;
        }
    }
}

} // namespace chrono_compare
