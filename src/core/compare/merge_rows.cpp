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

#include "merge_rows.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// merge_rows.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Without a center a line of one side is a change of that side
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

// What one side has for each line of the center, and what it has in between.
struct AlignedSide
{
    std::vector<int> partner;             // per center line
    std::vector<std::vector<int>> inserted; // before each center line, and at the end
};

AlignedSide alignedSide(const ComparedText &center, const ComparedText &side, const LineClassifier &classifier,
                        const AlignmentSettings &settings, const AlignmentConstraints &constraints,
                        const CompareControl &control)
{
    AlignedSide result;
    result.partner.assign(size_t(center.count()), -1);
    result.inserted.resize(size_t(center.count()) + 1);
    size_t next = 0;
    for (const LinePair &pair : alignLines(center, side, {0, center.count(), 0, side.count()}, classifier, settings,
                                           constraints, control)) {
        if (pair.left >= 0) {
            result.partner[size_t(pair.left)] = pair.right;
            next = size_t(pair.left) + 1;
        } else {
            result.inserted[next].push_back(pair.right);
        }
    }
    return result;
}

class MergeRowBuilder
{
public:
    MergeRowBuilder(const MergeSources &sources, const MergeSettings &settings, const CompareControl &control)
        : m_sources(sources), m_settings(settings), m_control(control), m_classifier(settings.importance, {})
    {
    }

    std::vector<MergeRow> run()
    {
        if (m_sources.center) {
            alignThree();
            for (MergeRow &row : m_rows)
                classifyThree(row);
        } else {
            alignTwo();
        }
        stopIfCancelled(m_control);
        for (MergeRow &row : m_rows)
            row.conflict = row.change == MergeChange::DifferentChange;
        if (m_sources.center) {
            if (m_settings.onlyDifferentChangeLines)
                joinInsertions();
            else
                joinNeighbors();
        }
        reportProgress(m_control, 100);
        return std::move(m_rows);
    }

private:
    CompareControl partOfControl(int from, int to) const
    {
        CompareControl part;
        part.isCancelled = m_control.isCancelled;
        if (m_control.progress)
            part.progress = [this, from, to](int percent) {
                m_control.progress(from + (to - from) * percent / 100);
            };
        return part;
    }

    void alignTwo()
    {
        for (const LinePair &pair :
             alignLines(m_sources.left, m_sources.right, {0, m_sources.left.count(), 0, m_sources.right.count()},
                        m_classifier, m_settings.alignment, m_settings.leftRight, partOfControl(0, 80))) {
            MergeRow row{pair.left, -1, pair.right};
            const DifferenceKind kind = relation(m_sources.left, pair.left, m_sources.right, pair.right);
            if (counts(kind)) {
                // Without a center nobody can tell which side changed a line; one that the other side does not have is
                // taken for added.
                row.change = row.right < 0   ? MergeChange::LeftChange
                             : row.left < 0 ? MergeChange::RightChange
                                            : MergeChange::DifferentChange;
                row.important = kind == DifferenceKind::Important;
            }
            m_rows.push_back(row);
        }
    }

    void alignThree()
    {
        const ComparedText &center = *m_sources.center;
        const AlignedSide left = alignedSide(center, m_sources.left, m_classifier, m_settings.alignment,
                                             m_settings.centerLeft, partOfControl(0, 40));
        const AlignedSide right = alignedSide(center, m_sources.right, m_classifier, m_settings.alignment,
                                              m_settings.centerRight, partOfControl(40, 80));
        for (size_t line = 0; line <= size_t(center.count()); ++line) {
            alignInsertions(left.inserted[line], right.inserted[line]);
            if (line < size_t(center.count()))
                m_rows.push_back({left.partner[line], int(line), right.partner[line]});
        }
    }

    // Both sides may have inserted the same lines at the same place.
    void alignInsertions(const std::vector<int> &left, const std::vector<int> &right)
    {
        if (left.empty() && right.empty())
            return;
        LineStretch stretch;
        if (!left.empty()) {
            stretch.left0 = left.front();
            stretch.left1 = left.back() + 1;
        }
        if (!right.empty()) {
            stretch.right0 = right.front();
            stretch.right1 = right.back() + 1;
        }
        CompareControl quiet;
        quiet.isCancelled = m_control.isCancelled;
        for (const LinePair &pair :
             alignLines(m_sources.left, m_sources.right, stretch, m_classifier, m_settings.alignment, {}, quiet))
            m_rows.push_back({pair.left, -1, pair.right});
    }

    bool counts(DifferenceKind kind) const
    {
        return kind == DifferenceKind::Important
               || (kind == DifferenceKind::Unimportant && !m_settings.ignoreUnimportant);
    }

    DifferenceKind relation(const ComparedText &first, int firstLine, const ComparedText &second,
                            int secondLine) const
    {
        if (firstLine < 0 && secondLine < 0)
            return DifferenceKind::Same;
        if ((firstLine >= 0 && first.ignoredLines.contains(firstLine))
            || (secondLine >= 0 && second.ignoredLines.contains(secondLine)))
            return DifferenceKind::Same;
        if (firstLine < 0)
            return orphanKind(m_classifier, second, secondLine, CompareSide::Right);
        if (secondLine < 0)
            return orphanKind(m_classifier, first, firstLine, CompareSide::Left);
        return compareWithEndings(m_classifier, first, firstLine, second, secondLine).kind;
    }

    void classifyThree(MergeRow &row) const
    {
        const DifferenceKind left = relation(*m_sources.center, row.center, m_sources.left, row.left);
        const DifferenceKind right = relation(*m_sources.center, row.center, m_sources.right, row.right);
        row.important = left == DifferenceKind::Important || right == DifferenceKind::Important;
        if (!counts(left) && !counts(right)) {
            row.important = false;
        } else if (!counts(right)) {
            row.change = MergeChange::LeftChange;
        } else if (!counts(left)) {
            row.change = MergeChange::RightChange;
        } else {
            const DifferenceKind sides = relation(m_sources.left, row.left, m_sources.right, row.right);
            row.change = counts(sides) ? MergeChange::DifferentChange : MergeChange::SameChange;
        }
    }

    static bool isInsertedByOne(const MergeRow &row)
    {
        return row.center < 0 && (row.change == MergeChange::LeftChange || row.change == MergeChange::RightChange);
    }

    // Different insertions at the same place belong together: taking the one
    // half and asking about the other would tear them apart.
    void joinInsertions()
    {
        const int count = int(m_rows.size());
        for (int first = 0; first < count; ++first) {
            int last = first;
            bool conflict = false;
            while (last < count && m_rows[size_t(last)].center < 0
                   && (m_rows[size_t(last)].conflict || isInsertedByOne(m_rows[size_t(last)]))) {
                conflict = conflict || m_rows[size_t(last)].conflict;
                ++last;
            }
            for (int row = first; conflict && row < last; ++row)
                m_rows[size_t(row)].conflict = true;
            first = std::max(first, last - 1);
        }
    }

    // Changes of the two sides that are near each other are one conflict. A run
    // of changes of one kind is taken whole.
    void joinNeighbors()
    {
        struct Run
        {
            int first;
            int last;
            MergeChange change;
        };
        std::vector<Run> runs;
        for (int row = 0; row < int(m_rows.size()); ++row) {
            const MergeChange change = m_rows[size_t(row)].change;
            if (change == MergeChange::Unchanged || change == MergeChange::SameChange)
                continue;
            if (!runs.empty() && runs.back().last + 1 == row && runs.back().change == change)
                runs.back().last = row;
            else
                runs.push_back({row, row, change});
        }
        for (size_t i = 1; i < runs.size(); ++i) {
            const Run &before = runs[i - 1];
            const Run &after = runs[i];
            const bool near = after.first - before.last - 1 <= m_settings.conflictDistance;
            const bool opposed = before.change != after.change || before.change == MergeChange::DifferentChange;
            for (int row = before.first; near && opposed && row <= after.last; ++row)
                m_rows[size_t(row)].conflict = true;
        }
    }

    const MergeSources &m_sources;
    const MergeSettings &m_settings;
    const CompareControl &m_control;
    LineClassifier m_classifier;
    std::vector<MergeRow> m_rows;
};

} // namespace

std::optional<std::vector<MergeRow>> mergeRows(const MergeSources &sources, const MergeSettings &settings,
                                               const CompareControl &control)
{
    try {
        return MergeRowBuilder(sources, settings, control).run();
    } catch (const CompareCancelled &) {
        return std::nullopt;
    }
}

} // namespace chrono_compare
