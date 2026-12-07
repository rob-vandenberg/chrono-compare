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

#include "textdocument/text_position.h"

// --- Version ------------------------------------------------------------
// text_position.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

TextPosition mapPosition(TextPosition position, const TextChange& change, bool stayInFront)
{
    if (change.rewrite || position < change.start || (stayInFront && position == change.start)) {
        return position;
    }
    // Deleted under the position.
    if (position < change.removedEnd) {
        return stayInFront ? change.start : change.insertedEnd;
    }
    TextPosition moved = position;
    moved.line += change.insertedEnd.line - change.removedEnd.line;
    if (position.line == change.removedEnd.line) {
        moved.column += change.insertedEnd.column - change.removedEnd.column;
    }
    return moved;
}

} // namespace chrono_compare
