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

#include <vector>

// --- Version ------------------------------------------------------------
// spreadsheet_format_sections.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

// One piece of the code of a number format, such as 0.00 or d-mmm-yy.
struct SpreadsheetFormatToken
{
    enum class Kind { Literal, Digit, Point, Comma, Percent, Exponent, Fraction, Date, AmPm, Elapsed, Text, General };

    Kind kind = Kind::Literal;
    QString text{}; // Literal: what is shown; the others: as it stands in the code, in lower case for dates
};

// A code has up to four sections: for positive and negative numbers, for zero and for texts, or with conditions.
struct SpreadsheetFormatSection
{
    std::vector<SpreadsheetFormatToken> tokens{};
    QString comparison{}; // of a condition; empty: none
    double limit = 0;

    bool has(SpreadsheetFormatToken::Kind kind) const;
    bool isDate() const;
    bool hasCondition() const { return !comparison.isEmpty(); }
    bool accepts(double value) const;
};

// Never empty.
std::vector<SpreadsheetFormatSection> spreadsheetFormatSections(const QString& code);

} // namespace chrono_compare
