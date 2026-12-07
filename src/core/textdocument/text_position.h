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

#include <QMetaType>

#include <algorithm>
#include <compare>

// --- Version ------------------------------------------------------------
// text_position.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// A place between two characters of a document, counted from 0.
struct TextPosition
{
    int line = 0;
    int column = 0;

    auto operator<=>(const TextPosition&) const = default;
};

struct TextRange
{
    TextPosition start;
    TextPosition end;

    bool isEmpty() const { return start == end; }
    bool operator==(const TextRange&) const = default;
};

struct TextSelection
{
    TextPosition anchor;
    TextPosition caret;

    TextRange range() const { return {std::min(anchor, caret), std::max(anchor, caret)}; }
    bool operator==(const TextSelection&) const = default;
};

// One change of a document: what stood between `start` and `removedEnd` became
// what stands between `start` and `insertedEnd`.
struct TextChange
{
    TextPosition start;
    TextPosition removedEnd;
    TextPosition insertedEnd;
    bool rewrite = false; // lines rewritten in place: positions stay on their line

    // The same change counted in lines, as small as it can be: whole lines put
    // in or taken out leave the line behind them alone.
    bool isWholeLines() const
    {
        return !rewrite && start.column == 0 && removedEnd.column == 0 && insertedEnd.column == 0;
    }
    int firstLine() const { return start.line; }
    int removedLines() const { return removedEnd.line - start.line + (isWholeLines() ? 0 : 1); }
    int insertedLines() const { return insertedEnd.line - start.line + (isWholeLines() ? 0 : 1); }
};

// Where a position is after the change. A position at the start of the change
// moves behind the new text, unless it is to stay in front of it.
TextPosition mapPosition(TextPosition position, const TextChange& change, bool stayInFront = false);

} // namespace chrono_compare

Q_DECLARE_METATYPE(chrono_compare::TextChange)
