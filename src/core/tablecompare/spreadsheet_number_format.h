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

#include "tablecompare/table_values.h"

#include <QString>

// --- Version ------------------------------------------------------------
// spreadsheet_number_format.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

// The formats that have a number instead of a code of their own. Empty: none has that number.
QString builtInNumberFormat(int number, const TableValueReader& region);

// The number as a spreadsheet shows it. Dates are numbers of days; `startsIn1904` says from when.
QString spreadsheetNumber(double value, const QString& format, bool startsIn1904, const TableValueReader& region);

// The number of a date and time (yyyy-mm-dd, hh:mm:ss or both), or nothing.
std::optional<double> spreadsheetDateNumber(const QString& isoDate, bool startsIn1904);

} // namespace chrono_compare
