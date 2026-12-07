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

#include "tablecompare/table_document.h"

#include <algorithm>
#include <utility>

// --- Version ------------------------------------------------------------
// table_document.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

void TableDocument::reset(std::vector<TableSheet> sheets)
{
    m_sheets.clear();
    for (TableSheet& sheet : sheets) {
        m_sheets.push_back(std::make_shared<TableSheet>(std::move(sheet)));
    }
    m_undo.clear();
    m_redo.clear();
    m_state = ++m_lastState;
    m_savedState = m_state;
}

TableSheet& TableDocument::writable(int sheet)
{
    std::shared_ptr<TableSheet>& own = m_sheets[size_t(sheet)];
    if (own.use_count() > 1) {
        own = std::make_shared<TableSheet>(*own);
    }
    return *own;
}

// Returns what undoes it.
TableEdit TableDocument::perform(const TableEdit& edit)
{
    TableEdit inverse;
    for (size_t from = 0; from < edit.size();) {
        size_t to = from;
        bool sameLength = true;
        while (to < edit.size() && edit[to].sheet == edit[from].sheet) {
            sameLength = sameLength && edit[to].removed == int(edit[to].inserted.size());
            ++to;
        }
        std::vector<TableRow>& rows = writable(edit[from].sheet).rows;
        if (sameLength) {
            for (size_t i = from; i < to; ++i) {
                TableSplice back{edit[i].sheet, edit[i].first, edit[i].removed, {}};
                for (size_t row = 0; row < edit[i].inserted.size(); ++row) {
                    back.inserted.push_back(std::exchange(rows[size_t(edit[i].first) + row], edit[i].inserted[row]));
                }
                inverse.push_back(std::move(back));
            }
        } else {
            std::vector<TableRow> result;
            result.reserve(rows.size());
            size_t next = 0;
            const auto keepUntil = [&](size_t end) {
                for (; next < end; ++next) {
                    result.push_back(std::move(rows[next]));
                }
            };
            for (size_t i = from; i < to; ++i) {
                const TableSplice& splice = edit[i];
                keepUntil(size_t(splice.first));
                TableSplice back{splice.sheet, int(result.size()), int(splice.inserted.size()), {}};
                for (int row = 0; row < splice.removed; ++row) {
                    back.inserted.push_back(std::move(rows[next++]));
                }
                result.insert(result.end(), splice.inserted.begin(), splice.inserted.end());
                inverse.push_back(std::move(back));
            }
            keepUntil(rows.size());
            rows = std::move(result);
        }
        from = to;
    }
    return inverse;
}

void TableDocument::apply(TableEdit edit)
{
    m_undo.push_back({perform(edit), m_state});
    m_redo.clear();
    m_state = ++m_lastState;
}

TableEdit TableDocument::undo()
{
    Step step = std::move(m_undo.back());
    m_undo.pop_back();
    m_redo.push_back({perform(step.edit), m_state});
    m_state = step.state;
    return step.edit;
}

TableEdit TableDocument::redo()
{
    Step step = std::move(m_redo.back());
    m_redo.pop_back();
    m_undo.push_back({perform(step.edit), m_state});
    m_state = step.state;
    return step.edit;
}

void TableDocument::forgetHistory()
{
    m_undo.clear();
    m_redo.clear();
}

void TableDocument::setSaved(quint64 state)
{
    m_savedState = state;
    if (m_state != state) {
        return; // edited while it was saved
    }
    for (int sheet = 0; sheet < sheetCount(); ++sheet) {
        const std::vector<TableRow>& rows = m_sheets[size_t(sheet)]->rows;
        if (std::ranges::any_of(rows, &TableRow::edited)) {
            for (TableRow& row : writable(sheet).rows) {
                row.edited = false;
            }
        }
    }
}

} // namespace chrono_compare
