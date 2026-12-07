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

#include <QString>

// --- Version ------------------------------------------------------------
// spreadsheet_decimal.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

// The 15 digits a spreadsheet keeps of a number that is not negative, and where its point stands:
// 0.d1d2d3... times 10 to the power of `exponent`. A number is rounded here by its digits, because a halve
// seldom is one as the machine keeps it.
struct SpreadsheetDecimal
{
    static constexpr int significantDigits = 15;

    QString digits{};
    int exponent = 0;

    explicit SpreadsheetDecimal(double value);

    // To that many places after the point; halves go up.
    void round(int places);
    QString beforePoint() const; // empty: 0
    QString afterPoint(int places) const;
};

} // namespace chrono_compare
