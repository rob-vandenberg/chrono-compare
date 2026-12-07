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

#include "hex/hex_visible_cells.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_visible_cells.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 context = 16;

} // namespace

HexVisibleCells::HexVisibleCells(const HexAlignment& alignment, HexFilter filter)
{
    if (filter == HexFilter::All) {
        add(0, alignment.cellCount());
        return;
    }
    for (size_t index = 0; index < alignment.ranges().size(); ++index) {
        const bool isSame = alignment.ranges()[index].kind == ByteRangeKind::Same;
        const qint64 start = alignment.cellStart(index);
        const qint64 end = alignment.cellStart(index + 1);
        if (filter == HexFilter::Same && isSame) {
            add(start, end);
        } else if (filter == HexFilter::Differences && !isSame) {
            add(std::max<qint64>(0, start - context), std::min(alignment.cellCount(), end + context));
        }
    }
}

// Joined with the last one where they touch.
void HexVisibleCells::add(qint64 start, qint64 end)
{
    if (!m_segments.empty()) {
        Segment& last = m_segments.back();
        if (start <= last.cell + last.length) {
            last.length = std::max(last.length, end - last.cell);
            m_count = last.visible + last.length;
            return;
        }
    }
    if (end > start) {
        m_segments.push_back({start, end - start, m_count});
        m_count += end - start;
    }
}

qint64 HexVisibleCells::toCell(qint64 visible) const
{
    if (m_segments.empty()) {
        return 0;
    }
    auto after = std::ranges::upper_bound(m_segments, visible, {}, &Segment::visible);
    if (after != m_segments.begin()) {
        --after;
    }
    return after->cell + std::clamp<qint64>(visible - after->visible, 0, after->length);
}

qint64 HexVisibleCells::fromCell(qint64 cell) const
{
    const auto after = std::ranges::upper_bound(m_segments, cell, {}, &Segment::cell);
    if (after == m_segments.begin()) {
        return 0;
    }
    const Segment& segment = *(after - 1);
    return segment.visible + std::min(cell - segment.cell, segment.length);
}

bool HexVisibleCells::isBreak(qint64 visible) const
{
    const auto found = std::ranges::lower_bound(m_segments, visible, {}, &Segment::visible);
    return found != m_segments.end() && found != m_segments.begin() && found->visible == visible;
}

std::vector<HexVisibleCells::Run> HexVisibleCells::runs(qint64 first, qint64 last) const
{
    std::vector<Run> result;
    auto segment = std::ranges::upper_bound(m_segments, first, {}, &Segment::visible);
    if (segment != m_segments.begin()) {
        --segment;
    }
    for (; segment != m_segments.end() && segment->visible < last; ++segment) {
        const qint64 from = std::max(first, segment->visible);
        const qint64 to = std::min(last, segment->visible + segment->length);
        if (from < to) {
            result.push_back({segment->cell + from - segment->visible, segment->cell + to - segment->visible});
        }
    }
    return result;
}

} // namespace chrono_compare
