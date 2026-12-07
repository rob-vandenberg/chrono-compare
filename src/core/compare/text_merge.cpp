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

#include "text_merge.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// text_merge.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The state of the output; lines of one side are taken without a center
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

// The nearest start after or before a row, where a start also counts as
// "before" when the row is inside its range.
int startAfter(const QList<int> &starts, int row, bool wrap)
{
    const auto found = std::ranges::upper_bound(starts, row);
    if (found != starts.end())
        return *found;
    return wrap && !starts.isEmpty() ? starts.first() : -1;
}

int startBefore(const QList<int> &starts, int rowStart, bool wrap)
{
    const auto found = std::ranges::lower_bound(starts, rowStart);
    if (found != starts.begin())
        return *(found - 1);
    return wrap && !starts.isEmpty() ? starts.last() : -1;
}

QList<int> sectionStarts(const QList<MergeSection> &sections, bool conflictsOnly)
{
    QList<int> starts;
    for (const MergeSection &section : sections) {
        if (conflictsOnly ? section.state == MergeState::Conflict : section.state != MergeState::Unchanged)
            starts.append(section.firstRow);
    }
    return starts;
}

} // namespace

std::optional<TextMerge> TextMerge::merge(const MergeSources &sources, const MergeSettings &settings,
                                          const CompareControl &control)
{
    std::optional<std::vector<MergeRow>> rows = mergeRows(sources, settings, control);
    if (!rows)
        return std::nullopt;
    TextMerge result;
    result.m_sources = sources;
    result.m_rows = std::move(*rows);
    for (int row = 0; row < int(result.m_rows.size()); ++row) {
        const MergeTake take = result.automaticTake(result.m_rows[size_t(row)]);
        if (!result.m_chunks.isEmpty() && result.m_chunks.last().take == take)
            ++result.m_chunks.last().rowCount;
        else
            result.m_chunks.append({row, 1, take, {}});
    }
    return result;
}

MergeTake TextMerge::automaticTake(const MergeRow &row) const
{
    if (row.conflict)
        return m_sources.center ? MergeTake::Center : MergeTake::Left;
    switch (row.change) {
    case MergeChange::SameChange:
    case MergeChange::LeftChange:
        return MergeTake::Left;
    case MergeChange::RightChange:
        return MergeTake::Right;
    default:
        return m_sources.center ? MergeTake::Center : MergeTake::Left;
    }
}

MergeState TextMerge::state(int row) const
{
    const MergeRow &shown = m_rows[size_t(row)];
    if (shown.conflict)
        return MergeState::Conflict;
    switch (shown.change) {
    case MergeChange::SameChange:
        return MergeState::SameChange;
    case MergeChange::LeftChange:
        return MergeState::LeftChange;
    case MergeChange::RightChange:
        return MergeState::RightChange;
    case MergeChange::DifferentChange:
        return MergeState::DifferentChange;
    default:
        return MergeState::Unchanged;
    }
}

QList<MergeSection> TextMerge::sections() const
{
    QList<MergeSection> result;
    for (int row = 0; row < int(m_rows.size()); ++row) {
        const MergeState rowState = state(row);
        if (!result.isEmpty() && result.last().state == rowState)
            ++result.last().rowCount;
        else
            result.append({row, 1, rowState});
    }
    return result;
}

MergeSection TextMerge::sectionOf(int row) const
{
    for (const MergeSection &section : sections()) {
        if (row >= section.firstRow && row <= section.lastRow())
            return section;
    }
    return {};
}

void TextMerge::replaceChunks(const MergeChunk &chunk)
{
    const int count = int(m_rows.size());
    MergeChunk placed = chunk;
    int last = std::min(chunk.lastRow(), count - 1);
    placed.firstRow = std::max(0, chunk.firstRow);
    for (const MergeChunk &old : m_chunks) {
        if (old.take == MergeTake::Edited && old.lastRow() >= placed.firstRow && old.firstRow <= last) {
            placed.firstRow = std::min(placed.firstRow, old.firstRow);
            last = std::max(last, old.lastRow());
        }
    }
    placed.rowCount = last - placed.firstRow + 1;
    if (placed.rowCount <= 0)
        return;
    QList<MergeChunk> result;
    bool isPlaced = false;
    for (const MergeChunk &old : m_chunks) {
        if (old.firstRow < placed.firstRow) {
            MergeChunk head = old;
            head.rowCount = std::min(old.lastRow(), placed.firstRow - 1) - old.firstRow + 1;
            result.append(head);
        }
        if (!isPlaced && old.lastRow() >= placed.firstRow) {
            result.append(placed);
            isPlaced = true;
        }
        if (old.lastRow() > last) {
            MergeChunk tail = old;
            tail.firstRow = std::max(old.firstRow, last + 1);
            tail.rowCount = old.lastRow() - tail.firstRow + 1;
            result.append(tail);
        }
    }
    m_chunks = result;
}

void TextMerge::take(int firstRow, int rowCount, MergeTake take)
{
    if (take == MergeTake::Edited || (take == MergeTake::Center && !m_sources.center))
        return;
    replaceChunks({firstRow, rowCount, take, {}});
    setConflict(firstRow, rowCount, false);
}

void TextMerge::edit(int firstRow, int rowCount, const QStringList &lines)
{
    replaceChunks({firstRow, rowCount, MergeTake::Edited, lines});
}

void TextMerge::setConflict(int firstRow, int rowCount, bool conflict)
{
    const int last = std::min(firstRow + rowCount, int(m_rows.size()));
    for (int row = std::max(0, firstRow); row < last; ++row)
        m_rows[size_t(row)].conflict = conflict;
}

MergeOutputState TextMerge::outputState() const
{
    MergeOutputState result{m_chunks, {}};
    for (int row = 0; row < int(m_rows.size()); ++row) {
        if (!m_rows[size_t(row)].conflict)
            continue;
        if (!result.conflicts.isEmpty() && result.conflicts.last().first + result.conflicts.last().second == row)
            ++result.conflicts.last().second;
        else
            result.conflicts.append({row, 1});
    }
    return result;
}

void TextMerge::setOutputState(const MergeOutputState &state)
{
    m_chunks = state.chunks;
    for (MergeRow &row : m_rows)
        row.conflict = false;
    for (const auto &[first, count] : state.conflicts)
        setConflict(first, count, true);
}

bool TextMerge::hasConflicts() const
{
    return std::ranges::any_of(m_rows, &MergeRow::conflict);
}

MergeStatistics TextMerge::statistics() const
{
    MergeStatistics result;
    for (const MergeSection &section : sections()) {
        switch (section.state) {
        case MergeState::Unchanged:
            result.unchangedLines += section.rowCount;
            continue;
        case MergeState::SameChange:
            result.sameChangeLines += section.rowCount;
            break;
        case MergeState::LeftChange:
            result.leftChangeLines += section.rowCount;
            break;
        case MergeState::RightChange:
            result.rightChangeLines += section.rowCount;
            break;
        case MergeState::DifferentChange:
            result.differentChangeLines += section.rowCount;
            break;
        case MergeState::Conflict:
            result.conflictLines += section.rowCount;
            ++result.conflictSections;
            break;
        }
        ++result.differenceSections;
    }
    return result;
}

int TextMerge::lineOf(const MergeRow &row, MergeSource source) const
{
    return source == MergeSource::Left ? row.left : source == MergeSource::Right ? row.right : row.center;
}

const ComparedText &TextMerge::textOf(MergeSource source) const
{
    return source == MergeSource::Left    ? m_sources.left
           : source == MergeSource::Right ? m_sources.right
                                          : *m_sources.center;
}

QList<MergeOutputLine> TextMerge::output() const
{
    QList<MergeOutputLine> result;
    const auto appendFrom = [&](const MergeChunk &chunk, MergeSource source) {
        for (int row = chunk.firstRow; row <= chunk.lastRow(); ++row) {
            const int line = lineOf(m_rows[size_t(row)], source);
            if (line >= 0) {
                const ComparedText &text = textOf(source);
                result.append({text.lines.at(line), text.ending(line), source, line, row});
            }
        }
    };
    for (const MergeChunk &chunk : m_chunks) {
        switch (chunk.take) {
        case MergeTake::Left:
            appendFrom(chunk, MergeSource::Left);
            break;
        case MergeTake::Center:
            appendFrom(chunk, MergeSource::Center);
            break;
        case MergeTake::Right:
            appendFrom(chunk, MergeSource::Right);
            break;
        case MergeTake::LeftThenRight:
            appendFrom(chunk, MergeSource::Left);
            appendFrom(chunk, MergeSource::Right);
            break;
        case MergeTake::RightThenLeft:
            appendFrom(chunk, MergeSource::Right);
            appendFrom(chunk, MergeSource::Left);
            break;
        case MergeTake::Edited:
            for (int line = 0; line < int(chunk.editedLines.size()); ++line)
                result.append({chunk.editedLines.at(line), ComparedLineEnding::Lf, MergeSource::Edited, line,
                               chunk.firstRow});
            break;
        }
    }
    // Typed lines get the ending of what is around them, and a last line
    // without an ending gets one when the merge put lines behind it.
    ComparedLineEnding usual = ComparedLineEnding::Lf;
    for (const MergeOutputLine &line : std::as_const(result)) {
        if (line.source != MergeSource::Edited && line.ending != ComparedLineEnding::None) {
            usual = line.ending;
            break;
        }
    }
    for (qsizetype i = 0; i < result.size(); ++i) {
        MergeOutputLine &line = result[i];
        const bool missing = line.ending == ComparedLineEnding::None && i + 1 < result.size();
        if (line.source == MergeSource::Edited || missing)
            line.ending = usual;
        else if (line.ending != ComparedLineEnding::None)
            usual = line.ending;
    }
    return result;
}

int TextMerge::nextDifferenceSection(int row, bool wrap) const
{
    return startAfter(sectionStarts(sections(), false), row, wrap);
}

int TextMerge::previousDifferenceSection(int row, bool wrap) const
{
    return startBefore(sectionStarts(sections(), false), sectionOf(row).firstRow, wrap);
}

int TextMerge::nextConflictSection(int row, bool wrap) const
{
    return startAfter(sectionStarts(sections(), true), row, wrap);
}

int TextMerge::previousConflictSection(int row, bool wrap) const
{
    return startBefore(sectionStarts(sections(), true), sectionOf(row).firstRow, wrap);
}

// Unchanged lines are the same on every side, so nothing was taken there.
QList<int> TextMerge::takenStarts(MergeSource side) const
{
    QList<int> starts;
    for (const MergeChunk &chunk : m_chunks) {
        const bool both = chunk.take == MergeTake::LeftThenRight || chunk.take == MergeTake::RightThenLeft;
        const bool taken = side == MergeSource::Edited  ? chunk.take == MergeTake::Edited
                           : side == MergeSource::Left  ? chunk.take == MergeTake::Left || both
                           : side == MergeSource::Right ? chunk.take == MergeTake::Right || both
                                                        : chunk.take == MergeTake::Center;
        if (!taken)
            continue;
        bool inside = false;
        for (int row = chunk.firstRow; row <= chunk.lastRow(); ++row) {
            const bool changed = side == MergeSource::Edited || state(row) != MergeState::Unchanged;
            if (changed && !inside)
                starts.append(row);
            inside = changed;
        }
    }
    return starts;
}

int TextMerge::nextTaken(MergeSource side, int row, bool wrap) const
{
    return startAfter(takenStarts(side), row, wrap);
}

int TextMerge::previousTaken(MergeSource side, int row, bool wrap) const
{
    return startBefore(takenStarts(side), row, wrap);
}

int TextMerge::nextEdit(int row, bool wrap) const
{
    return startAfter(takenStarts(MergeSource::Edited), row, wrap);
}

int TextMerge::previousEdit(int row, bool wrap) const
{
    return startBefore(takenStarts(MergeSource::Edited), row, wrap);
}

} // namespace chrono_compare
