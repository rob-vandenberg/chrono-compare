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

#include <QString>

#include <utility>
#include <vector>

// --- Version ------------------------------------------------------------
// text_lines.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

enum class LineEnding {
    None,                   // the last line of a file that does not end with a line ending
    LineFeed,               // Unix
    CarriageReturnLineFeed, // Windows
    CarriageReturn,         // Mac
    Artificial,             // broken by the characters per line limit; not written to the file
};

struct TextLine
{
    QString text;
    LineEnding ending = LineEnding::None;

    bool operator==(const TextLine& other) const = default;
};

// A file that ends with a line ending has no empty line after it; an empty file has no lines.
using TextLines = std::vector<TextLine>;

QString lineEndingText(LineEnding ending);
// The line ending most lines have, for new lines; Unix when there are none.
LineEnding dominantLineEnding(const TextLines& lines);
bool hasMixedLineEndings(const TextLines& lines);
// Gives every line this ending; a last line without one keeps none.
void convertLineEndings(TextLines& lines, LineEnding ending);
void trimTrailingWhitespace(TextLines& lines);
void convertLeadingSpacesToTabs(TextLines& lines, int tabStop);

// Cuts decoded text into lines, piece by piece.
class LineSplitter
{
public:
    // charactersPerLineLimit 0: none. A Ctrl+Z ends the lines when asked to.
    LineSplitter(int charactersPerLineLimit, bool controlZIsEndOfFile);

    void feed(const QString& text);
    void finish();

    TextLines takeLines() { return std::move(m_lines); }
    // Ctrl+Z and all that follows it, so that saving can keep it.
    QString textAfterEnd() const { return m_textAfterEnd; }

private:
    void append(const QChar* begin, qsizetype length);
    void endLine(LineEnding ending);

    qsizetype m_limit;
    bool m_controlZIsEndOfFile;
    bool m_ended = false;
    bool m_afterCarriageReturn = false;
    QString m_line;
    TextLines m_lines;
    QString m_textAfterEnd;
};

} // namespace chrono_compare
