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

// --- Version ------------------------------------------------------------
// document_operations.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

class TextDocument;

// What Tab and the indent commands put in.
struct IndentSettings
{
    int tabStop = 8;
    bool insertSpaces = false;

    // One step of indentation at the start of a line.
    QString unit() const;
    // What brings a line from one displayed column to another.
    QString filling(int from, int to) const;
};

// Each is one undo step. Lines without text are not indented.
void increaseIndent(TextDocument& document, int firstLine, int lastLine, const IndentSettings& settings);
void decreaseIndent(TextDocument& document, int firstLine, int lastLine, const IndentSettings& settings);

// The Convert File commands: the whole document.
void trimTrailingWhitespace(TextDocument& document);
void convertLeadingSpacesToTabs(TextDocument& document, int tabStop);
void convertTabsToSpaces(TextDocument& document, int tabStop);
void convertLineEndings(TextDocument& document, LineEnding ending);

// Where a Backspace just behind the indentation of a line brings it: the
// indentation of the nearest line above that has less.
int previousIndentation(const TextDocument& document, int line, int tabStop);

} // namespace chrono_compare
