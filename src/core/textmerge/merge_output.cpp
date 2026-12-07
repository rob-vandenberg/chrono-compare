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

#include "textmerge/merge_output.h"

#include "textcompare/copy_lines.h"
#include "textdocument/comparison_rows.h"

#include <QScopedValueRollback>

// --- Version ------------------------------------------------------------
// merge_output.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

namespace {

LineEnding documentEnding(ComparedLineEnding ending)
{
    switch (ending) {
    case ComparedLineEnding::Lf:
        return LineEnding::LineFeed;
    case ComparedLineEnding::CrLf:
        return LineEnding::CarriageReturnLineFeed;
    case ComparedLineEnding::Cr:
        return LineEnding::CarriageReturn;
    case ComparedLineEnding::None:
        break;
    }
    return LineEnding::None;
}

// More lines that are far apart are one edit.
constexpr int mostSeparateEdits = 200;

bool isOfBothSides(MergeTake take)
{
    return take == MergeTake::LeftThenRight || take == MergeTake::RightThenLeft;
}

} // namespace

MergeOutput::MergeOutput(TextDocument& document, QObject* parent)
    : QObject(parent)
    , m_document(document)
{
    connect(&document, &TextDocument::changed, this, &MergeOutput::follow);
    connect(&document, &TextDocument::editingFinished, this, &MergeOutput::finishEditing);
}

void MergeOutput::setMerge(const TextMerge& merge)
{
    m_merge = std::make_unique<TextMerge>(merge);
    TextLines lines;
    for (const MergeOutputLine& line : merge.output()) {
        lines.push_back({line.text, documentEnding(line.ending)});
    }
    {
        const QScopedValueRollback guard(m_writing, true);
        m_document.setLines(std::move(lines));
    }
    m_touched = false;
    m_states.clear();
    m_states.insert(m_document.undoPosition(), m_merge->outputState());
    indexLines();
    emit changed();
}

void MergeOutput::reset()
{
    m_merge.reset();
    m_states.clear();
    m_rows.clear();
    m_sources.clear();
    m_touched = false;
    const QScopedValueRollback guard(m_writing, true);
    m_document.setLines({});
}

void MergeOutput::indexLines()
{
    m_rows.clear();
    m_sources.clear();
    m_preferredRow = -1;
    const QList<MergeOutputLine> output = m_merge->output();
    m_rows.reserve(size_t(output.size()));
    qsizetype line = 0;
    for (const MergeChunk& chunk : m_merge->chunks()) {
        // Lines of two sides, and typed ones, stand under each other from the start of their range.
        const bool inOrder = chunk.take == MergeTake::Edited || isOfBothSides(chunk.take);
        const int lineCount = chunk.take == MergeTake::Edited ? int(chunk.editedLines.size()) : -1;
        for (int number = 0; line < output.size(); ++line, ++number) {
            const MergeOutputLine& shown = output.at(line);
            const bool belongs = lineCount >= 0 ? number < lineCount
                                                : shown.row >= chunk.firstRow && shown.row <= chunk.lastRow()
                    && shown.source != MergeSource::Edited;
            if (!belongs) {
                break;
            }
            m_rows.push_back(inOrder ? std::min(chunk.firstRow + number, chunk.lastRow()) : shown.row);
            m_sources.push_back(shown.source);
        }
    }
    m_lineCount = m_document.fileLineCount();
}

void MergeOutput::write(const TextMerge& merge)
{
    const QList<MergeOutputLine> output = merge.output();
    const int oldCount = m_document.fileLineCount();
    const int newCount = int(output.size());
    const auto same = [&](int oldLine, int newLine) {
        return m_document.line(oldLine) == output.at(newLine).text;
    };
    int start = 0;
    while (start < std::min(oldCount, newCount) && same(start, start)) {
        ++start;
    }
    int end = 0;
    while (end < std::min(oldCount, newCount) - start && same(oldCount - 1 - end, newCount - 1 - end)) {
        ++end;
    }
    TextLines lines;
    for (int line = start; line < newCount - end; ++line) {
        // The output keeps its own line endings; only its end can be without one.
        const bool isOpen = output.at(line).ending == ComparedLineEnding::None;
        lines.push_back({output.at(line).text, isOpen ? LineEnding::None : m_document.newLineEnding()});
    }
    const QScopedValueRollback guard(m_writing, true);
    // Undone, the caret is where the change was.
    const TextSelection place{{start, 0}, {start, 0}};
    m_document.beginGroup(place);
    replaceFileLines(m_document, start, oldCount - start - end, std::move(lines));
    m_document.endGroup(place);
    m_document.closeUndoStep();
}

void MergeOutput::take(int firstRow, int rowCount, MergeTake take)
{
    if (!m_merge) {
        return;
    }
    m_merge->take(firstRow, rowCount, take);
    write(*m_merge);
    m_touched = true;
    m_states.insert(m_document.undoPosition(), m_merge->outputState());
    indexLines();
    emit changed();
}

void MergeOutput::setConflict(int firstRow, int rowCount, bool conflict)
{
    if (!m_merge) {
        return;
    }
    m_merge->setConflict(firstRow, rowCount, conflict);
    m_touched = true;
    m_states.insert(m_document.undoPosition(), m_merge->outputState());
    emit changed();
}

std::pair<int, int> MergeOutput::widened(int firstRow, int lastRow) const
{
    for (bool again = true; again;) {
        again = false;
        for (const MergeChunk& chunk : m_merge->chunks()) {
            const bool isWhole = chunk.take == MergeTake::Edited || isOfBothSides(chunk.take);
            if (isWhole && chunk.firstRow <= lastRow && chunk.lastRow() >= firstRow
                && (chunk.firstRow < firstRow || chunk.lastRow() > lastRow)) {
                firstRow = std::min(firstRow, chunk.firstRow);
                lastRow = std::max(lastRow, chunk.lastRow());
                again = true;
            }
        }
    }
    return {firstRow, lastRow};
}

// Lines put in before this one go into a row without a line when there is one
// there, else to the line above.
int MergeOutput::insertionRow(int line) const
{
    const int rowCount = int(m_merge->rows().size());
    const int above = line > 0 ? rowOfLine(line - 1) : -1;
    const int below = line < int(m_rows.size()) ? rowOfLine(line) : rowCount;
    if (m_preferredRow > above && m_preferredRow < below) {
        return m_preferredRow;
    }
    if (above + 1 < below) {
        return above + 1;
    }
    return above >= 0 ? above : std::min(below, rowCount - 1);
}

void MergeOutput::follow(const TextChange& change)
{
    if (m_writing || !m_merge || m_document.isReplaying()) {
        return;
    }
    const LineEdit edit = comparedEdit(m_document, CompareSide::Left, change, m_lineCount);
    m_lineCount = m_document.fileLineCount();
    if (m_merge->rows().empty()) {
        return;
    }
    if (!change.rewrite) {
        followEdit(edit);
        return;
    }
    // Only the lines that became others are edited, such as those that were trimmed when they were saved.
    const QList<MergeOutputLine> before = m_merge->output();
    QList<LineEdit> edits;
    for (int line = edit.firstLine; line < edit.firstLine + edit.insertedCount && line < before.size(); ++line) {
        if (before.at(line).text == m_document.line(line)) {
            continue;
        }
        if (!edits.isEmpty() && edits.last().firstLine + edits.last().insertedCount == line) {
            ++edits.last().insertedCount;
            ++edits.last().removedCount;
        } else {
            edits.append({CompareSide::Left, line, 1, 1});
        }
    }
    if (edits.size() > mostSeparateEdits) {
        followEdit(edit);
        return;
    }
    for (const LineEdit& one : std::as_const(edits)) {
        followEdit(one);
    }
}

void MergeOutput::followEdit(const LineEdit& edit)
{
    int firstRow = -1;
    int lastRow = -1;
    if (edit.removedCount > 0) {
        firstRow = rowOfLine(edit.firstLine);
        lastRow = rowOfLine(edit.firstLine + edit.removedCount - 1);
    } else if (edit.insertedCount > 0) {
        firstRow = lastRow = insertionRow(edit.firstLine);
    } else {
        return;
    }
    std::tie(firstRow, lastRow) = widened(std::max(0, firstRow), std::max(0, lastRow));
    // The lines of those rows as they are now.
    const int moved = edit.insertedCount - edit.removedCount;
    int from = edit.firstLine;
    while (from > 0 && rowOfLine(from - 1) >= firstRow) {
        --from;
    }
    int end = edit.firstLine + edit.removedCount; // in the lines before the edit
    while (end < int(m_rows.size()) && rowOfLine(end) <= lastRow) {
        ++end;
    }
    QStringList lines;
    for (int line = from; line < end + moved; ++line) {
        lines.append(m_document.line(line));
    }
    m_merge->edit(firstRow, lastRow - firstRow + 1, lines);
    indexLines();
}

void MergeOutput::finishEditing()
{
    if (m_writing || !m_merge) {
        return;
    }
    const int position = m_document.undoPosition();
    if (m_document.isReplaying()) {
        if (const auto known = m_states.constFind(position); known != m_states.constEnd()) {
            m_merge->setOutputState(*known);
        }
        indexLines();
    } else {
        m_states.insert(position, m_merge->outputState());
        m_touched = true;
    }
    emit changed();
}

} // namespace chrono_compare
