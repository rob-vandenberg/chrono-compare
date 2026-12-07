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

#include "textdocument/text_position.h"
#include "textdocument/text_row_model.h"

#include <array>
#include <vector>

// --- Version ------------------------------------------------------------
// aligned_rows.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// One row of panes whose lines stand beside each other.
struct AlignedRow
{
    static constexpr int maximumSides = 4;

    std::array<int, maximumSides> lines{-1, -1, -1, -1};
    int source = -1; // the row of the comparison it shows, the first one when collapsed; -1: none yet
    int hidden = 0;  // more than 0: stands for this many hidden rows
};

// The rows of a comparison or a merge, shared by its panes. Between an edit and
// the new result of the comparison they follow the edit by themselves.
class AlignedRows : public QObject
{
    Q_OBJECT

public:
    explicit AlignedRows(QObject* parent = nullptr);

    // Before any rows are set; the documents outlive this object.
    int addSide(TextDocument& document);
    int sideCount() const { return int(m_documents.size()); }
    const TextDocument& document(int side) const { return *m_documents[size_t(side)]; }

    // `hidesLines`: some lines may be in no row.
    void setRows(std::vector<AlignedRow> rows, bool hidesLines);
    const std::vector<AlignedRow>& rows() const { return m_rows; }
    bool hidesLines() const { return m_hidesLines; }
    int rowOfLine(int side, int line) const;
    // The first row that shows the row of the comparison, or the nearest one.
    int rowOfSource(int source) const;
    void prepareInsertionAt(int row) { m_preferredRow = row; }

signals:
    void rowsChanged();

private:
    void follow(size_t side, const TextChange& change);
    void insertLines(size_t side, int line, int count, int behindRow);
    void removeLines(size_t side, int line, int count);

    std::vector<TextDocument*> m_documents;
    std::vector<AlignedRow> m_rows;
    bool m_hidesLines = false;
    int m_preferredRow = -1;
    // Made when asked for; empty after a change.
    mutable std::array<std::vector<int>, AlignedRow::maximumSides> m_rowOfLine;
};

// One side of aligned rows, as a pane shows it.
class AlignedSideModel : public TextRowModel
{
    Q_OBJECT

public:
    AlignedSideModel(AlignedRows& rows, int side, QObject* parent = nullptr);

    int rowCount() const override { return int(m_rows.rows().size()); }
    TextRow row(int row) const override;
    int rowOfLine(int line) const override { return m_rows.rowOfLine(m_side, line); }
    bool hidesLines() const override { return m_rows.hidesLines(); }
    void prepareInsertionAt(int row) override { m_rows.prepareInsertionAt(row); }

private:
    AlignedRows& m_rows;
    int m_side;
};

} // namespace chrono_compare
