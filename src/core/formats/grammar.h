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

#include <QList>
#include <QString>
#include <QStringList>

// --- Version ------------------------------------------------------------
// grammar.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// How a grammar item finds its text.
enum class GrammarItemKind {
    Basic,     // one text or regular expression
    Delimited, // from a starting delimiter to an ending one, or to the end of the line
    List,      // any of a list of tokens
    Columns,   // a range of columns of every line
    Lines,     // a number of lines, from a line that holds a text (page headings)
};

// One way to recognize an element such as "Comment". Several items may describe the same element.
struct GrammarItem
{
    QString element;
    GrammarItemKind kind = GrammarItemKind::Basic;
    // Basic: the text. Delimited: the starting delimiter. Lines: the text in the first line.
    QString text;
    QString endText; // Delimited; empty: only the end of the line ends it
    bool stopAtEndOfLine = false;
    QString escapeCharacter; // Delimited; one character or none
    QStringList tokens;      // List
    int firstColumn = 1;     // Columns, counted from 1, in characters
    int lastColumn = 1;
    bool toEndOfLine = false;
    int lineCount = 1; // Lines
    bool orFirstLine = false;
    bool matchCase = false;
    bool regularExpression = false;
    // Whether a difference of case in this element is an important difference.
    bool caseSensitive = true;

    bool operator==(const GrammarItem& other) const = default;
};

// Items higher in the list take precedence.
using Grammar = QList<GrammarItem>;

// Every element once, in the order of its first item.
QStringList grammarElementNames(const Grammar& grammar);
// One readable line, as "Comment = text from // to end of line".
QString grammarItemDescription(const GrammarItem& item);
// Why the item can match nothing (an invalid expression, an empty text); empty when it is fine.
QString grammarItemProblem(const GrammarItem& item);

} // namespace chrono_compare
