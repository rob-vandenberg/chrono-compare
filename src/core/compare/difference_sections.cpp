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

#include "difference_sections.h"

#include <algorithm>
#include <climits>

// --- Version ------------------------------------------------------------
// difference_sections.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

// Looks for a difference that `wanted` accepts, row by row from a position.
template<typename RowWanted, typename Wanted>
std::optional<DifferencePosition> findDifference(const TextComparison &comparison, DifferencePosition from,
                                                 int step, bool wrap, RowWanted rowWanted, Wanted wanted)
{
    const int count = int(comparison.rows().size());
    if (count == 0)
        return std::nullopt;
    int row = std::clamp(from.row, 0, count - 1);
    // With wrapping, the row of the start is looked at once more at the end.
    for (int visited = 0; visited <= count; ++visited) {
        if (rowWanted(comparison.rows()[size_t(row)])) {
            const QList<LineDifference> differences = comparison.differences(row);
            const int size = int(differences.size());
            int index = step > 0 ? 0 : size - 1;
            if (visited == 0)
                index = step > 0 ? std::max(0, from.difference == INT_MAX ? size : from.difference + 1)
                                 : std::min(size - 1, from.difference - 1);
            for (; index >= 0 && index < size; index += step) {
                if (wanted(differences.at(index)))
                    return DifferencePosition{row, index};
            }
        }
        row += step;
        if (row < 0 || row >= count) {
            if (!wrap)
                return std::nullopt;
            row = row < 0 ? count - 1 : 0;
        }
    }
    return std::nullopt;
}

std::optional<DifferencePosition> findText(const TextComparison &comparison, DifferencePosition from, int step,
                                           bool ignoreUnimportant, bool wrap)
{
    return findDifference(
        comparison, from, step, wrap,
        [=](const ComparisonRow &row) { return row.effectiveKind(ignoreUnimportant) != DifferenceKind::Same; },
        [=](const LineDifference &difference) {
            return !ignoreUnimportant || difference.kind == DifferenceKind::Important;
        });
}

std::optional<DifferencePosition> findReplacement(const TextComparison &comparison, DifferencePosition from,
                                                  int step, bool wrap)
{
    return findDifference(
        comparison, from, step, wrap,
        [](const ComparisonRow &row) { return !row.isOrphan() && row.kind != DifferenceKind::Same; },
        [](const LineDifference &difference) { return difference.replacement; });
}

} // namespace

QList<DifferenceSection> differenceSections(const TextComparison &comparison, const SectionOptions &options)
{
    QList<DifferenceSection> sections;
    const std::vector<ComparisonRow> &rows = comparison.rows();
    for (int row = 0; row < int(rows.size()); ++row) {
        const DifferenceKind kind = rows[size_t(row)].effectiveKind(options.ignoreUnimportant);
        if (kind == DifferenceKind::Same)
            continue;
        if (!options.linesAreIndependent && !sections.isEmpty() && sections.last().lastRow() + 1 == row) {
            ++sections.last().rowCount;
            sections.last().kind = std::max(sections.last().kind, kind);
        } else {
            sections.append({row, 1, kind});
        }
    }
    return sections;
}

int sectionAt(const QList<DifferenceSection> &sections, int row)
{
    const auto found = std::ranges::lower_bound(sections, row, {}, &DifferenceSection::lastRow);
    return found != sections.end() && found->firstRow <= row ? int(found - sections.begin()) : -1;
}

int nextSection(const QList<DifferenceSection> &sections, int row, bool wrap)
{
    const auto found = std::ranges::upper_bound(sections, row, {}, &DifferenceSection::firstRow);
    if (found != sections.end())
        return int(found - sections.begin());
    return wrap && !sections.isEmpty() ? 0 : -1;
}

int previousSection(const QList<DifferenceSection> &sections, int row, bool wrap)
{
    const auto found = std::ranges::lower_bound(sections, row, {}, &DifferenceSection::lastRow);
    if (found != sections.begin())
        return int(found - sections.begin()) - 1;
    return wrap ? int(sections.size()) - 1 : -1;
}

std::optional<DifferencePosition> nextDifference(const TextComparison &comparison, DifferencePosition from,
                                                 bool ignoreUnimportant, bool wrap)
{
    return findText(comparison, from, 1, ignoreUnimportant, wrap);
}

std::optional<DifferencePosition> previousDifference(const TextComparison &comparison, DifferencePosition from,
                                                     bool ignoreUnimportant, bool wrap)
{
    return findText(comparison, from, -1, ignoreUnimportant, wrap);
}

std::optional<DifferencePosition> nextReplacement(const TextComparison &comparison, DifferencePosition from,
                                                  bool wrap)
{
    return findReplacement(comparison, from, 1, wrap);
}

std::optional<DifferencePosition> previousReplacement(const TextComparison &comparison, DifferencePosition from,
                                                      bool wrap)
{
    return findReplacement(comparison, from, -1, wrap);
}

ComparisonStatistics comparisonStatistics(const TextComparison &comparison, const SectionOptions &options)
{
    ComparisonStatistics result;
    for (const ComparisonRow &row : comparison.rows()) {
        result.replacementLines += row.replacement;
        if (row.ignored) {
            ++result.ignoredLines;
            continue;
        }
        const bool important = row.kind == DifferenceKind::Important;
        if (row.right < 0)
            ++(important ? result.importantLeftOrphans : result.unimportantLeftOrphans);
        else if (row.left < 0)
            ++(important ? result.importantRightOrphans : result.unimportantRightOrphans);
        else if (row.kind == DifferenceKind::Same)
            ++result.sameLines;
        else
            ++(important ? result.importantLines : result.unimportantLines);
    }
    for (const DifferenceSection &section : differenceSections(comparison, options)) {
        ++result.differenceSections;
        result.importantSections += section.kind == DifferenceKind::Important;
    }
    return result;
}

QList<ThumbnailLine> thumbnail(const TextComparison &comparison, int maximumLines, bool ignoreUnimportant)
{
    const std::vector<ComparisonRow> &rows = comparison.rows();
    const qint64 count = std::min<qint64>(qint64(rows.size()), std::max(0, maximumLines));
    QList<ThumbnailLine> result(count);
    if (count == 0)
        return result;
    for (qint64 i = 0; i < qint64(rows.size()); ++i) {
        ThumbnailLine &line = result[i * count / qint64(rows.size())];
        const ComparisonRow &row = rows[size_t(i)];
        const DifferenceKind kind = row.effectiveKind(ignoreUnimportant);
        // A stronger difference decides alone which sides are shown.
        if (kind > line.kind)
            line = {kind, false, false};
        if (kind == line.kind) {
            line.left = line.left || row.left >= 0;
            line.right = line.right || row.right >= 0;
        }
    }
    return result;
}

} // namespace chrono_compare
