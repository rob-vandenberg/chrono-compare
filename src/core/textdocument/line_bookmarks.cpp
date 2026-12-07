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

#include "textdocument/line_bookmarks.h"

#include "textdocument/text_document.h"

// --- Version ------------------------------------------------------------
// line_bookmarks.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

LineBookmarks::LineBookmarks(TextDocument& document, QObject* parent)
    : QObject(parent)
    , m_document(document)
{
    m_lines.fill(-1);
    connect(&document, &TextDocument::changed, this, &LineBookmarks::follow);
    connect(&document, &TextDocument::contentReset, this, [this] {
        // The file was read again: the bookmarks stay where they were.
        for (int& line : m_lines) {
            line = std::min(line, m_document.lineCount() - 1);
        }
        emit changed();
    });
}

void LineBookmarks::toggle(int number, int line)
{
    int& place = m_lines[size_t(number)];
    place = place == line ? -1 : line;
    emit changed();
}

void LineBookmarks::clear()
{
    m_lines.fill(-1);
    emit changed();
}

int LineBookmarks::bookmarkAt(int line) const
{
    const auto found = std::find(m_lines.begin(), m_lines.end(), line);
    return line < 0 || found == m_lines.end() ? -1 : int(found - m_lines.begin());
}

void LineBookmarks::follow(const TextChange& change)
{
    for (int& line : m_lines) {
        if (line >= 0) {
            // A line split behind its start keeps its bookmark on the first part.
            const bool atStart = change.start.column == 0 && change.start.line == line;
            const TextPosition place{line, 0};
            line = mapPosition(place, change, atStart && !change.isWholeLines()).line;
        }
    }
    emit changed();
}

} // namespace chrono_compare
