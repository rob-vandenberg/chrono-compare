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

#include "formats/file_format.h"
#include "tablecompare/table_rows.h"

// --- Version ------------------------------------------------------------
// html_tables.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// The tables of an HTML page, one sheet each, in the order they start in; a table within a table is a sheet of
// its own. Pages are read as they are: whatever is missing or wrong in them is passed over.
std::vector<TableSheet> htmlTables(const QString& text, TableFormatSettings::FirstLine firstLine,
                                   const std::stop_token& stop = {});

} // namespace chrono_compare
