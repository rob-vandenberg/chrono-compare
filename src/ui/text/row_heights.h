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

#include <vector>

// --- Version ------------------------------------------------------------
// row_heights.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// How many lines of the screen each row takes; a wrapped row takes several.
class RowHeights
{
public:
    // Every row takes one.
    void setUniform(int rows);
    void setParts(const std::vector<int>& partsPerRow);

    int rowCount() const { return m_rows; }
    int total() const { return m_starts.empty() ? m_rows : m_starts.back(); }
    int startOfRow(int row) const;
    int partsOfRow(int row) const { return startOfRow(row + 1) - startOfRow(row); }
    // The row at a place, and which part of it.
    struct Place
    {
        int row = 0;
        int part = 0;
    };
    Place placeAt(int screenLine) const;

private:
    int m_rows = 0;
    std::vector<int> m_starts; // per row and one more; empty when every row takes one
};

} // namespace chrono_compare
