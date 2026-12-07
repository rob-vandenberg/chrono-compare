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

#include "hex/hex_content.h"

// --- Version ------------------------------------------------------------
// hex_document.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// The editable bytes of one side, with undo and redo.
class HexDocument
{
public:
    const HexContent& content() const { return m_content; }
    // New bytes, without history.
    void reset(const HexContent& content);

    void apply(const HexSpans& spans);
    // Replaces just what the last edit put there; both are undone as one (the second digit of a byte).
    void amend(const HexSpans& spans);
    size_t undoCount() const { return m_undo.size(); }
    // What was changed back or again, to be followed by what shows it.
    HexSpans undo();
    HexSpans redo();

    // Tells one state of the bytes from another, also after undo.
    quint64 state() const { return m_undo.empty() ? m_firstState : m_undo.back().state; }
    bool isModified() const { return state() != m_savedState; }
    void setSaved(quint64 state) { m_savedState = state; }
    // The same bytes, read from elsewhere (the file just saved).
    void rebase(const HexContent& content) { m_content = content; }

    // The bytes and the saved state stay: after Recompare nothing can be undone.
    void forgetHistory();

private:
    struct Edit
    {
        HexSpans forward; // of the bytes before it
        HexSpans back;    // of the bytes after it
        quint64 state;    // after it
    };

    HexContent m_content;
    std::vector<Edit> m_undo;
    std::vector<Edit> m_redo;
    quint64 m_lastState = 0;
    quint64 m_firstState = 0;
    quint64 m_savedState = 0;
};

// The replacements that bring back what these replaced.
HexSpans reversedSpans(const HexContent& before, const HexSpans& spans);

} // namespace chrono_compare
