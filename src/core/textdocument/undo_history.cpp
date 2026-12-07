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

#include "textdocument/undo_history.h"

// --- Version ------------------------------------------------------------
// undo_history.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

void UndoHistory::begin(EditKind kind, const TextSelection& before)
{
    if (m_depth++ == 0) {
        m_open = {kind, {}, before, before};
    }
}

void UndoHistory::add(TextEdit edit)
{
    m_open.edits.push_back(std::move(edit));
}

bool UndoHistory::end(const TextSelection& after)
{
    if (--m_depth > 0 || m_open.edits.empty()) {
        return false;
    }
    m_open.after = after;
    if (m_savedReachable && m_saved > m_position) {
        m_savedReachable = false;
    }
    m_groups.resize(m_position);
    if (mergesWithLast(m_open)) {
        UndoGroup& last = m_groups.back();
        for (TextEdit& edit : m_open.edits) {
            last.edits.push_back(std::move(edit));
        }
        last.after = after;
    } else {
        m_groups.push_back(std::move(m_open));
        ++m_position;
    }
    m_open = {};
    m_mayMerge = true;
    return true;
}

bool UndoHistory::mergesWithLast(const UndoGroup& group) const
{
    if (!m_mayMerge || m_groups.empty() || group.kind == EditKind::Other || m_groups.back().kind != group.kind
        || group.edits.size() != 1 || (m_savedReachable && m_saved == m_position)) {
        return false;
    }
    const TextEdit& last = m_groups.back().edits.back();
    const TextEdit& next = group.edits.front();
    if (last.inserted.size() > 1 || next.inserted.size() > 1 || last.removed.size() > 1 || next.removed.size() > 1) {
        return false;
    }
    switch (group.kind) {
    case EditKind::Typing: {
        // A word and the space behind it are one step.
        const QString& before = last.inserted.back().text;
        const QString& now = next.inserted.back().text;
        const bool newWord = !before.isEmpty() && before.back().isSpace() && !now.isEmpty() && !now.front().isSpace();
        return !newWord && next.start == fragmentEnd(last.start, last.inserted);
    }
    case EditKind::Backspace:
        return fragmentEnd(next.start, next.removed) == last.start;
    case EditKind::Delete:
        return next.start == last.start;
    case EditKind::Other:
        break;
    }
    return false;
}

const UndoGroup& UndoHistory::takeUndo()
{
    close();
    return m_groups[--m_position];
}

const UndoGroup& UndoHistory::takeRedo()
{
    close();
    return m_groups[m_position++];
}

void UndoHistory::setSaved()
{
    m_saved = m_position;
    m_savedReachable = true;
    close();
}

void UndoHistory::forget()
{
    const bool modified = isModified();
    reset();
    m_savedReachable = !modified;
}

void UndoHistory::reset()
{
    *this = UndoHistory();
}

TextPosition fragmentEnd(TextPosition start, const TextLines& fragment)
{
    const int lastLength = int(fragment.back().text.size());
    if (fragment.size() == 1) {
        return {start.line, start.column + lastLength};
    }
    return {start.line + int(fragment.size()) - 1, lastLength};
}

} // namespace chrono_compare
