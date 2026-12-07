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

#include "folders/background_jobs.h"
#include "tablecompare/table_editor.h"
#include "textdocument/text_search.h"

// --- Version ------------------------------------------------------------
// table_finder.h 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Find and Replace All search on another thread
// v0.2.27: Initial release

namespace chrono_compare {

struct TableFindRequest
{
    SearchOptions search{};
    QString replaceWith{};
    bool left = true;
    bool right = true;
};

// Finds and replaces in the cells on display, row by row. The cells are searched on another thread, on copies; the
// result is taken only when the tables are still the ones it was worked out from.
class TableFinder : public QObject
{
    Q_OBJECT

public:
    TableFinder(TableDisplay& display, TableCursor& cursor, TableEditor& editor, QObject* parent = nullptr);

    void setRequest(const TableFindRequest& request) { m_request = request; }
    bool canFind() const { return !m_request.search.text.isEmpty(); }
    // Starts the search; found() or message() tells the outcome.
    void find(bool forward);
    // Replaces in the cell of the cursor when it holds a match, and goes on to the next one.
    void replace();
    // Starts it; message() tells how many cells were changed.
    void replaceAll();

signals:
    void message(const QString& text);
    void found();
    void searching(bool running);

private:
    struct Place
    {
        TableSide side;
        int row;
        int column;
    };
    struct FindJob;
    struct ReplaceJob;
    bool isSearched(TableSide side) const { return side == TableSide::Left ? m_request.left : m_request.right; }
    bool isValid(const TextSearch& search);
    void takeFound(const FindJob& job, std::optional<Place> place);
    void replacedAll(const ReplaceJob& job, const std::array<TableEditor::CellTexts, 2>& texts, int count);

    TableDisplay& m_display;
    TableCursor& m_cursor;
    TableEditor& m_editor;
    TableFindRequest m_request;
    folders::BackgroundJobs m_jobs{1};
};

} // namespace chrono_compare
