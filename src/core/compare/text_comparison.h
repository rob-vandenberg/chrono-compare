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

#include "compare_control.h"
#include "line_aligner.h"
#include "line_detail.h"
#include "text_compare_settings.h"

#include <memory>
#include <optional>
#include <vector>

// --- Version ------------------------------------------------------------
// text_comparison.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: A type named apart from the one of the grammars
// v0.0.4: Initial release

namespace chrono_compare {

// One row of the display: two lines side by side, or an orphan line.
struct ComparisonRow
{
    int left = -1;
    int right = -1;
    DifferenceKind kind = DifferenceKind::Same;
    bool ignored = false;     // suppressed by the person; kind still says what it is
    bool replacement = false; // has a difference a text replacement made unimportant

    bool isOrphan() const { return left < 0 || right < 0; }
    // What the row counts as in the display and in navigation.
    DifferenceKind effectiveKind(bool ignoreUnimportant = false) const
    {
        if (ignored || (ignoreUnimportant && kind == DifferenceKind::Unimportant))
            return DifferenceKind::Same;
        return kind;
    }
};

// Lines of one side replaced by others, in the numbering before the edit.
// Lines whose grammar elements changed (a comment opened above them) are part
// of the edit: count them on both sides of it.
struct LineEdit
{
    CompareSide side = CompareSide::Left;
    int firstLine = 0;
    int removedCount = 0;
    int insertedCount = 0;
};

// The result of comparing two texts. It never changes after it is made, so it
// can be made by a worker and handed to the window; copying it is cheap.
class TextComparison
{
public:
    // Empty when the job was cancelled.
    static std::optional<TextComparison> compare(const ComparedText &left, const ComparedText &right,
                                                 const TextCompareSettings &settings,
                                                 const CompareControl &control = {});

    // The same comparison after an edit; `text` is the edited side as it is
    // now. Only the lines around the edit are compared again. Manual alignments
    // and isolated lines move along.
    std::optional<TextComparison> afterEdit(const ComparedText &text, const LineEdit &edit,
                                            const CompareControl &control = {}) const;

    const std::vector<ComparisonRow> &rows() const { return *m_rows; }
    const ComparedText &left() const { return m_left; }
    const ComparedText &right() const { return m_right; }
    const TextCompareSettings &settings() const { return m_settings; }

    // The differences inside one row, for coloring; a whole orphan line is one
    // difference. Made when asked for: it is only needed for the rows on screen.
    QList<LineDifference> differences(int row) const;

    // The row that shows a line; -1 when there is no such line.
    int rowOfLine(CompareSide side, int line) const;

private:
    TextComparison(const ComparedText &left, const ComparedText &right, const TextCompareSettings &settings);
    ComparedLine classifiedLine(CompareSide side, int line) const;
    ComparisonRow classified(const LinePair &pair) const;
    std::vector<ComparisonRow> compareStretch(const LineStretch &stretch, const CompareControl &control) const;

    ComparedText m_left;
    ComparedText m_right;
    TextCompareSettings m_settings;
    std::shared_ptr<const LineClassifier> m_classifier;
    std::shared_ptr<const std::vector<ComparisonRow>> m_rows;
};

// The differences in the endings and the text of two lines.
LineVerdict compareWithEndings(const LineClassifier &classifier, const ComparedText &left, int leftLine,
                               const ComparedText &right, int rightLine);

// What a line with nothing beside it counts as.
DifferenceKind orphanKind(const LineClassifier &classifier, const ComparedText &text, int line, CompareSide side);

} // namespace chrono_compare
