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

#include "compare/text_comparison.h"
#include "textdocument/text_document.h"

// --- Version ------------------------------------------------------------
// copy_lines.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Replacing lines of a file for others
// v0.0.12: Initial release

namespace chrono_compare {

// Rows of a comparison that follow each other.
struct RowRange
{
    int firstRow = 0;
    int rowCount = 0;
};

// Puts whole lines in the place of the file's lines [first, first + count).
// A line without an ending gets one, except at the end of the file. Returns
// whether anything changed.
bool replaceFileLines(TextDocument& document, int first, int count, TextLines lines);

// Makes the lines of `target` in these rows those of `source`, as one undo
// step. The documents are as the comparison knows them; the ranges are sorted.
// Line endings are those of the target unless the comparison looks at them.
// Returns whether anything changed.
bool copyRows(const TextComparison& comparison, CompareSide from, const QList<RowRange>& ranges,
              const TextDocument& source, TextDocument& target);

} // namespace chrono_compare
