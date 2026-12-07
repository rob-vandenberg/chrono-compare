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

#include "tablecompare/table_rows.h"

#include <memory>

// --- Version ------------------------------------------------------------
// table_document.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// Some rows of a sheet that others take the place of.
struct TableSplice
{
    int sheet = 0;
    int first = 0;
    int removed = 0;
    std::vector<TableRow> inserted{};
};

// What is done in one step: splices that do not overlap, ascending, with the places before the step.
using TableEdit = std::vector<TableSplice>;

using TableSheets = std::vector<std::shared_ptr<const TableSheet>>;

// The tables of one side, with what was edited. A snapshot stays as it is; it costs nothing until the next edit.
class TableDocument
{
public:
    void reset(std::vector<TableSheet> sheets);

    int sheetCount() const { return int(m_sheets.size()); }
    const TableSheet& sheet(int index) const { return *m_sheets[size_t(index)]; }
    TableSheets snapshot() const { return {m_sheets.begin(), m_sheets.end()}; }

    void apply(TableEdit edit);
    size_t undoCount() const { return m_undo.size(); }
    // Both return what was done to the rows.
    TableEdit undo();
    TableEdit redo();
    void forgetHistory();

    // Names the contents; the same number is the same contents.
    quint64 state() const { return m_state; }
    bool isModified() const { return m_state != m_savedState; }
    void setSaved(quint64 state);

private:
    struct Step
    {
        TableEdit edit;
        quint64 state = 0; // after it was done
    };

    TableEdit perform(const TableEdit& edit);
    TableSheet& writable(int sheet);

    std::vector<std::shared_ptr<TableSheet>> m_sheets;
    std::vector<Step> m_undo;
    std::vector<Step> m_redo;
    quint64 m_state = 0;
    quint64 m_savedState = 0;
    quint64 m_lastState = 0;
};

} // namespace chrono_compare
