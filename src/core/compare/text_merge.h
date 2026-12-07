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

#include "merge_rows.h"

// --- Version ------------------------------------------------------------
// text_merge.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The state of the output; lines of one side are taken without a center
// v0.0.4: Initial release

namespace chrono_compare {

// What the display and its filters show a row or a section as.
enum class MergeState { Unchanged, SameChange, LeftChange, RightChange, DifferentChange, Conflict };

// What the output holds for a range of rows.
enum class MergeTake { Left, Center, Right, LeftThenRight, RightThenLeft, Edited };

enum class MergeSource { Left, Center, Right, Edited };

// A contiguous range of rows in the same state.
struct MergeSection
{
    int firstRow = 0;
    int rowCount = 0;
    MergeState state = MergeState::Unchanged;

    int lastRow() const { return firstRow + rowCount - 1; }
};

// A contiguous range of rows whose output was taken in the same way.
struct MergeChunk
{
    int firstRow = 0;
    int rowCount = 0;
    MergeTake take = MergeTake::Center;
    QStringList editedLines; // only of MergeTake::Edited

    int lastRow() const { return firstRow + rowCount - 1; }
};

struct MergeOutputLine
{
    QString text;
    ComparedLineEnding ending = ComparedLineEnding::Lf;
    MergeSource source = MergeSource::Center;
    int sourceLine = -1; // in the source; for Edited the line within the edit
    int row = -1;        // the row it belongs to; the first of the range when edited
};

struct MergeStatistics
{
    int unchangedLines = 0;
    int sameChangeLines = 0;
    int leftChangeLines = 0;
    int rightChangeLines = 0;
    int differentChangeLines = 0;
    int conflictLines = 0;
    int conflictSections = 0;
    int differenceSections = 0;
};

// What became of the output, without the sources: small, so that every undo
// step can keep one.
struct MergeOutputState
{
    QList<MergeChunk> chunks;
    QList<std::pair<int, int>> conflicts; // first row and number of rows
};

// A merge of two versions, with or without their common ancestor, into an
// output. It starts as the automatic merge: what only one side changed is
// taken from it, and a conflict stays as the center has it. Without a center,
// a line of one side only is taken, and a changed line is a conflict that shows
// the left.
class TextMerge
{
public:
    // Empty when the job was cancelled.
    static std::optional<TextMerge> merge(const MergeSources &sources, const MergeSettings &settings,
                                          const CompareControl &control = {});

    const MergeSources &sources() const { return m_sources; }
    const std::vector<MergeRow> &rows() const { return m_rows; }
    MergeState state(int row) const;

    // Every row is in exactly one section, the unchanged ones too.
    QList<MergeSection> sections() const;
    // Every row is in exactly one chunk.
    const QList<MergeChunk> &chunks() const { return m_chunks; }
    MergeSection sectionOf(int row) const;

    // Takes a range of rows (a section, the selection, the current line) from a
    // source and clears its conflict. Text the person typed has no rows of its
    // own: a range that touches an edited range replaces it whole.
    void take(int firstRow, int rowCount, MergeTake take);
    // Replaces the output of a range of rows by typed text.
    void edit(int firstRow, int rowCount, const QStringList &lines);
    // Sets or clears the conflict mark; the output stays as it is.
    void setConflict(int firstRow, int rowCount, bool conflict);

    MergeOutputState outputState() const;
    void setOutputState(const MergeOutputState &state);

    bool hasConflicts() const;
    MergeStatistics statistics() const;
    QList<MergeOutputLine> output() const;

    // The first row of the next or previous section; -1 when there is none.
    int nextDifferenceSection(int row, bool wrap = false) const;
    int previousDifferenceSection(int row, bool wrap = false) const;
    int nextConflictSection(int row, bool wrap = false) const;
    int previousConflictSection(int row, bool wrap = false) const;
    // The first row of the next or previous range of changes where a side was taken.
    int nextTaken(MergeSource side, int row, bool wrap = false) const;
    int previousTaken(MergeSource side, int row, bool wrap = false) const;
    // The first row of the next or previous range the person edited.
    int nextEdit(int row, bool wrap = false) const;
    int previousEdit(int row, bool wrap = false) const;

private:
    MergeTake automaticTake(const MergeRow &row) const;
    int lineOf(const MergeRow &row, MergeSource source) const;
    const ComparedText &textOf(MergeSource source) const;
    void replaceChunks(const MergeChunk &chunk);
    QList<int> takenStarts(MergeSource side) const;

    MergeSources m_sources;
    std::vector<MergeRow> m_rows;
    QList<MergeChunk> m_chunks;
};

} // namespace chrono_compare
