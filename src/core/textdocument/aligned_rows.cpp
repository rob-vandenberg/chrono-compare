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

#include "textdocument/aligned_rows.h"

#include "textdocument/text_document.h"

// --- Version ------------------------------------------------------------
// aligned_rows.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

AlignedRows::AlignedRows(QObject* parent)
    : QObject(parent)
{
}

int AlignedRows::addSide(TextDocument& document)
{
    const size_t side = m_documents.size();
    Q_ASSERT(side < size_t(AlignedRow::maximumSides));
    m_documents.push_back(&document);
    connect(&document, &TextDocument::changed, this, [this, side](const TextChange& change) { follow(side, change); });
    return int(side);
}

void AlignedRows::setRows(std::vector<AlignedRow> rows, bool hidesLines)
{
    m_rows = std::move(rows);
    m_hidesLines = hidesLines;
    m_preferredRow = -1;
    for (auto& index : m_rowOfLine) {
        index.clear();
    }
    emit rowsChanged();
}

int AlignedRows::rowOfLine(int side, int line) const
{
    std::vector<int>& index = m_rowOfLine[size_t(side)];
    if (index.empty()) {
        index.assign(size_t(document(side).lineCount()), 0);
        size_t next = 0; // the first line without a row
        int place = 0;   // where lines without a row of their own are found
        for (size_t row = 0; row < m_rows.size(); ++row) {
            const int shown = m_rows[row].lines[size_t(side)];
            if (m_rows[row].hidden > 0) {
                place = int(row);
            } else if (shown >= 0 && size_t(shown) < index.size()) {
                for (; next < size_t(shown); ++next) {
                    index[next] = place;
                }
                place = int(row);
                index[size_t(shown)] = place;
                next = size_t(shown) + 1;
            }
        }
        for (; next < index.size(); ++next) {
            index[next] = place;
        }
    }
    return line >= 0 && size_t(line) < index.size() ? index[size_t(line)] : 0;
}

int AlignedRows::rowOfSource(int source) const
{
    int nearest = 0;
    for (size_t row = 0; row < m_rows.size(); ++row) {
        if (m_rows[row].source > source) {
            break;
        }
        if (m_rows[row].source >= 0) {
            nearest = int(row);
        }
    }
    return nearest;
}

void AlignedRows::follow(size_t side, const TextChange& change)
{
    const int first = change.firstLine();
    const int removed = change.removedLines();
    const int inserted = change.insertedLines();
    if (removed == inserted || m_rows.empty()) {
        return;
    }
    const int kept = std::min(removed, inserted);
    if (removed > inserted) {
        removeLines(side, first + kept, removed - inserted);
    } else {
        // Behind the last kept line, or before the line that is now behind them.
        const int behindRow = kept > 0 ? rowOfLine(int(side), first + kept - 1) : -1;
        insertLines(side, first + kept, inserted - removed, behindRow);
    }
    m_preferredRow = -1;
    for (auto& index : m_rowOfLine) {
        index.clear();
    }
    emit rowsChanged();
}

void AlignedRows::removeLines(size_t side, int line, int count)
{
    auto kept = m_rows.begin();
    for (AlignedRow& row : m_rows) {
        int& shown = row.lines[side];
        bool empty = false;
        if (shown >= line + count) {
            shown -= count;
        } else if (shown >= line) {
            shown = -1;
            empty = row.hidden == 0 && std::all_of(row.lines.begin(), row.lines.end(), [](int l) { return l < 0; });
        }
        if (!empty) {
            *kept++ = row;
        }
    }
    m_rows.erase(kept, m_rows.end());
}

void AlignedRows::insertLines(size_t side, int line, int count, int behindRow)
{
    const auto isGap = [this, side](int row) {
        return row >= 0 && row < int(m_rows.size()) && m_rows[size_t(row)].hidden == 0
               && m_rows[size_t(row)].lines[side] < 0;
    };
    int place = behindRow + 1;
    if (behindRow < 0) {
        place = rowOfLine(int(side), std::min(line, m_documents[side]->lineCount() - count - 1));
        while (isGap(place - 1)) {
            --place;
        }
    }
    // The gap row the person is in, when only gaps are before it.
    int gap = place;
    while (gap < m_preferredRow && isGap(gap)) {
        ++gap;
    }
    if (gap == m_preferredRow && isGap(gap)) {
        place = gap;
    }
    for (AlignedRow& row : m_rows) {
        if (row.lines[side] >= line) {
            row.lines[side] += count;
        }
    }
    // The gaps of this side that stand there are filled first.
    for (; count > 0 && isGap(place); ++place, ++line, --count) {
        m_rows[size_t(place)].lines[side] = line;
    }
    std::vector<AlignedRow> added(size_t(count), AlignedRow{});
    for (int i = 0; i < count; ++i) {
        added[size_t(i)].lines[side] = line + i;
    }
    m_rows.insert(m_rows.begin() + std::min(place, int(m_rows.size())), added.begin(), added.end());
}

AlignedSideModel::AlignedSideModel(AlignedRows& rows, int side, QObject* parent)
    : TextRowModel(parent)
    , m_rows(rows)
    , m_side(side)
{
    connect(&rows, &AlignedRows::rowsChanged, this, &TextRowModel::rowsChanged);
}

TextRow AlignedSideModel::row(int row) const
{
    const AlignedRow& aligned = m_rows.rows()[size_t(row)];
    const int line = aligned.lines[size_t(m_side)];
    if (aligned.hidden > 0) {
        return {TextRow::Kind::Collapsed, line, aligned.hidden};
    }
    if (line < 0 || line >= m_rows.document(m_side).lineCount()) {
        return {TextRow::Kind::Gap, -1, 0};
    }
    const bool isEnd = m_rows.document(m_side).isEndLine(line);
    return {isEnd ? TextRow::Kind::EndLine : TextRow::Kind::Line, line, 0};
}

} // namespace chrono_compare
