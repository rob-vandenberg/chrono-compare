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

#include "text_comparison.h"

#include <optional>

// --- Version ------------------------------------------------------------
// difference_sections.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

struct SectionOptions
{
    bool ignoreUnimportant = false;
    bool linesAreIndependent = false; // file format: every line is its own section
};

// A contiguous range of rows with differences.
struct DifferenceSection
{
    int firstRow = 0;
    int rowCount = 0;
    DifferenceKind kind = DifferenceKind::Important;

    int lastRow() const { return firstRow + rowCount - 1; }
};

QList<DifferenceSection> differenceSections(const TextComparison &comparison, const SectionOptions &options = {});

// The index of the section that holds the row, of the first one after it, and
// of the last one before it; -1 when there is none. With `wrap` the search goes
// on at the other end.
int sectionAt(const QList<DifferenceSection> &sections, int row);
int nextSection(const QList<DifferenceSection> &sections, int row, bool wrap = false);
int previousSection(const QList<DifferenceSection> &sections, int row, bool wrap = false);

// One difference within a row: the `difference`th of TextComparison::differences().
struct DifferencePosition
{
    int row = 0;
    int difference = 0;

    bool operator==(const DifferencePosition &) const = default;
};

// The difference text after or before a position. To search from outside a
// difference, pass -1 (before the first of the row) or INT_MAX (after the last).
std::optional<DifferencePosition> nextDifference(const TextComparison &comparison, DifferencePosition from,
                                                 bool ignoreUnimportant = false, bool wrap = false);
std::optional<DifferencePosition> previousDifference(const TextComparison &comparison, DifferencePosition from,
                                                     bool ignoreUnimportant = false, bool wrap = false);

// The next or previous text that a replacement made unimportant.
std::optional<DifferencePosition> nextReplacement(const TextComparison &comparison, DifferencePosition from,
                                                  bool wrap = false);
std::optional<DifferencePosition> previousReplacement(const TextComparison &comparison, DifferencePosition from,
                                                      bool wrap = false);

struct ComparisonStatistics
{
    int sameLines = 0;
    int unimportantLines = 0; // both sides present
    int importantLines = 0;   // both sides present
    int unimportantLeftOrphans = 0;
    int importantLeftOrphans = 0;
    int unimportantRightOrphans = 0;
    int importantRightOrphans = 0;
    int ignoredLines = 0;
    int replacementLines = 0;
    int differenceSections = 0;
    int importantSections = 0;

    // Whether the rules call the two texts different.
    bool hasImportantDifferences() const
    {
        return importantLines + importantLeftOrphans + importantRightOrphans > 0;
    }
};

ComparisonStatistics comparisonStatistics(const TextComparison &comparison, const SectionOptions &options = {});

// One line of the thumbnail: what it shows for each side.
struct ThumbnailLine
{
    DifferenceKind kind = DifferenceKind::Same;
    bool left = false;  // the left side has a line here
    bool right = false; // the right side has a line here
};

// One entry per row; when there are more rows than `maximumLines`, each entry
// stands for several rows and shows their strongest difference.
QList<ThumbnailLine> thumbnail(const TextComparison &comparison, int maximumLines, bool ignoreUnimportant = false);

} // namespace chrono_compare
