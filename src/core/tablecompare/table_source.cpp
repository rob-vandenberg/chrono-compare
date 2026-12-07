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

#include "tablecompare/table_source.h"

#include "tablecompare/spreadsheet_source.h"
#include "tablecompare/text_table_source.h"

// --- Version ------------------------------------------------------------
// table_source.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Spreadsheets
// v0.2.27: Initial release

namespace chrono_compare {

const TableSource& tableSourceFor(const TableReadRequest& request)
{
    // The last one reads everything.
    static const std::vector<std::shared_ptr<const TableSource>> sources{std::make_shared<SpreadsheetSource>(),
                                                                         std::make_shared<TextTableSource>()};
    for (const auto& source : sources) {
        if (source->reads(request)) {
            return *source;
        }
    }
    return *sources.back();
}

} // namespace chrono_compare
