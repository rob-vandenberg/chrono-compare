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

#include <QObject>

#include <array>

// --- Version ------------------------------------------------------------
// line_bookmarks.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

class TextDocument;

// The ten numbered bookmarks of a document; they follow its edits.
class LineBookmarks : public QObject
{
    Q_OBJECT

public:
    static constexpr int count = 10;

    explicit LineBookmarks(TextDocument& document, QObject* parent = nullptr);

    // Puts the bookmark on the line, or takes it away when it is there.
    void toggle(int number, int line);
    void clear();
    // The line of a bookmark, and the lowest bookmark on a line; -1 when there is none.
    int line(int number) const { return m_lines[size_t(number)]; }
    int bookmarkAt(int line) const;

signals:
    void changed();

private:
    void follow(const TextChange& change);

    TextDocument& m_document;
    std::array<int, count> m_lines;
};

} // namespace chrono_compare
