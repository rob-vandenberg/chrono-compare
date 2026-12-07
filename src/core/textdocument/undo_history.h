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

#include "files/text_lines.h"
#include "textdocument/text_position.h"

#include <vector>

// --- Version ------------------------------------------------------------
// undo_history.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The place in the undo steps
// v0.0.8: Initial release

namespace chrono_compare {

// What a group of edits is, so that typing a word is undone as one step.
enum class EditKind { Other, Typing, Backspace, Delete };

// One edit with all that is needed to take it back.
struct TextEdit
{
    TextPosition start;
    TextLines removed;
    TextLines inserted;
    std::vector<char> editedBefore; // per removed line, whether it counted as edited
    bool rewrite = false;
};

struct UndoGroup
{
    EditKind kind = EditKind::Other;
    std::vector<TextEdit> edits;
    TextSelection before;
    TextSelection after;
};

// The edits of a document, unlimited, and which of them are saved.
class UndoHistory
{
public:
    void begin(EditKind kind, const TextSelection& before);
    void add(TextEdit edit);
    // False: nothing was added, or an outer group is still open.
    bool end(const TextSelection& after);
    bool isOpen() const { return m_depth > 0; }

    int position() const { return int(m_position); }
    bool canUndo() const { return m_position > 0; }
    bool canRedo() const { return m_position < m_groups.size(); }
    // The group to take back or to do again; the position moves along.
    const UndoGroup& takeUndo();
    const UndoGroup& takeRedo();

    // The next edit starts a group of its own.
    void close() { m_mayMerge = false; }
    bool isModified() const { return !m_savedReachable || m_position != m_saved; }
    void setSaved();
    // Forgets every step, not whether there is something to save.
    void forget();
    void reset();

private:
    bool mergesWithLast(const UndoGroup& group) const;

    std::vector<UndoGroup> m_groups;
    UndoGroup m_open;
    size_t m_position = 0;
    size_t m_saved = 0;
    int m_depth = 0;
    bool m_savedReachable = true;
    bool m_mayMerge = false;
};

// Where a piece of text ends when it is put in at `start`.
TextPosition fragmentEnd(TextPosition start, const TextLines& fragment);

} // namespace chrono_compare
