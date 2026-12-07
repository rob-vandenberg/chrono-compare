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

#include "compare/text_merge.h"
#include "textdocument/text_document.h"

#include <QHash>

#include <memory>

// --- Version ------------------------------------------------------------
// merge_output.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

// The output of a merge being edited: keeps the merge and the document of the
// output together, whatever is taken, typed or undone.
class MergeOutput : public QObject
{
    Q_OBJECT

public:
    // The document outlives the output.
    explicit MergeOutput(TextDocument& document, QObject* parent = nullptr);

    // A new merge: the document becomes its automatic output.
    void setMerge(const TextMerge& merge);
    void reset();

    bool hasMerge() const { return m_merge != nullptr; }
    const TextMerge& merge() const { return *m_merge; }
    // Whether the person changed the automatic output, or a conflict mark.
    bool isTouched() const { return m_touched; }

    // Rows of the merge, as one undo step.
    void take(int firstRow, int rowCount, MergeTake take);
    void setConflict(int firstRow, int rowCount, bool conflict);

    // The row of the merge that a line of the document stands in.
    int rowOfLine(int line) const { return line >= 0 && line < int(m_rows.size()) ? m_rows[size_t(line)] : -1; }
    // Where a line of the document comes from.
    MergeSource sourceOfLine(int line) const
    {
        return line >= 0 && line < int(m_sources.size()) ? m_sources[size_t(line)] : MergeSource::Edited;
    }
    // A line is about to be put in this row, which has none.
    void prepareInsertionAt(int row) { m_preferredRow = row; }

signals:
    // Of the merge or the document; the rows on display are to be made again.
    void changed();

private:
    void follow(const TextChange& change);
    void followEdit(const LineEdit& edit);
    void finishEditing();
    void indexLines();
    void write(const TextMerge& merge);
    int insertionRow(int line) const;
    // Edited ranges and ranges of two sides are changed whole.
    std::pair<int, int> widened(int firstRow, int lastRow) const;

    TextDocument& m_document;
    std::unique_ptr<TextMerge> m_merge;
    std::vector<int> m_rows;            // per line of the output
    std::vector<MergeSource> m_sources; // the same
    QHash<int, MergeOutputState> m_states; // per number of undo steps done
    bool m_writing = false;
    bool m_touched = false;
    int m_preferredRow = -1;
    int m_lineCount = 0;
};

} // namespace chrono_compare
