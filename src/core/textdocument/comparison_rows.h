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

#include "compare/difference_sections.h"
#include "textdocument/aligned_rows.h"

#include <QSet>

// --- Version ------------------------------------------------------------
// comparison_rows.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

class TextDocument;

// A document as the comparison takes it: endings and lines, shared with it.
ComparedText comparedText(const TextDocument& document);
// An edit as the comparison takes it, called while the document tells of it;
// `linesBefore` is how many lines the file had in the comparison so far.
LineEdit comparedEdit(const TextDocument& document, CompareSide side, const TextChange& change, int linesBefore);

// Which rows of a comparison are shown.
struct ComparisonRowFilter
{
    enum class Show { All, Differences, Same, None };

    Show show = Show::All;
    bool context = false; // with Differences: also the lines around them
    int contextLines = 6;
    bool ignoreUnimportant = false;
    bool showFilteredLineCounts = true; // a row that stands for the hidden ones
    QSet<int> expanded;                 // the first rows of hidden stretches the person opened
};

// The rows to show, with a last one for the ends of the files.
std::vector<AlignedRow> comparisonRows(const TextComparison& comparison, const ComparisonRowFilter& filter,
                                       const TextDocument& left, const TextDocument& right);

// The rows on display as the thumbnail shows them.
QList<ThumbnailLine> thumbnailOfRows(const TextComparison& comparison, const std::vector<AlignedRow>& rows,
                                     bool ignoreUnimportant = false);

} // namespace chrono_compare
