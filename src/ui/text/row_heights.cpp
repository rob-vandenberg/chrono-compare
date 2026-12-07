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

#include "text/row_heights.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// row_heights.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

void RowHeights::setUniform(int rows)
{
    m_rows = rows;
    m_starts.clear();
}

void RowHeights::setParts(const std::vector<int>& partsPerRow)
{
    m_rows = int(partsPerRow.size());
    m_starts.assign(1, 0);
    m_starts.reserve(partsPerRow.size() + 1);
    for (const int parts : partsPerRow) {
        m_starts.push_back(m_starts.back() + std::max(1, parts));
    }
}

int RowHeights::startOfRow(int row) const
{
    row = std::clamp(row, 0, m_rows);
    return m_starts.empty() ? row : m_starts[size_t(row)];
}

RowHeights::Place RowHeights::placeAt(int screenLine) const
{
    if (m_rows == 0) {
        return {};
    }
    screenLine = std::clamp(screenLine, 0, total() - 1);
    if (m_starts.empty()) {
        return {screenLine, 0};
    }
    const auto next = std::upper_bound(m_starts.begin(), m_starts.end(), screenLine);
    const int row = int(next - m_starts.begin()) - 1;
    return {row, screenLine - m_starts[size_t(row)]};
}

} // namespace chrono_compare
