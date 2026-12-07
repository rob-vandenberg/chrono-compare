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

#include "formats/grammar_building.h"

// --- Version ------------------------------------------------------------
// grammar_building.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare::grammar_building {

GrammarItem expression(const char* element, const char* pattern, Case letters)
{
    GrammarItem item;
    item.element = QString::fromUtf8(element);
    item.kind = GrammarItemKind::Basic;
    item.text = QString::fromUtf8(pattern);
    item.regularExpression = true;
    item.matchCase = letters == Case::Matters;
    item.caseSensitive = letters == Case::Matters;
    return item;
}

GrammarItem words(const char* element, const char* spaceSeparated, Case letters)
{
    GrammarItem item;
    item.element = QString::fromUtf8(element);
    item.kind = GrammarItemKind::List;
    item.tokens = QString::fromUtf8(spaceSeparated).simplified().split(QLatin1Char(' '));
    item.matchCase = letters == Case::Matters;
    item.caseSensitive = letters == Case::Matters;
    return item;
}

GrammarItem block(const char* element, const char* start, const char* end, const char* escape)
{
    GrammarItem item;
    item.element = QString::fromUtf8(element);
    item.kind = GrammarItemKind::Delimited;
    item.text = QString::fromUtf8(start);
    item.endText = QString::fromUtf8(end);
    item.escapeCharacter = QString::fromUtf8(escape);
    item.matchCase = true;
    return item;
}

GrammarItem inLine(const char* element, const char* start, const char* end, const char* escape)
{
    GrammarItem item = block(element, start, end, escape);
    item.stopAtEndOfLine = true;
    return item;
}

GrammarItem toEndOfLine(const char* element, const char* start)
{
    return inLine(element, start, "");
}

GrammarItem blockBetween(const char* element, const char* startPattern, const char* endPattern, const char* escape)
{
    GrammarItem item = block(element, startPattern, endPattern, escape);
    item.regularExpression = true;
    return item;
}

GrammarItem columns(const char* element, int first, int last)
{
    GrammarItem item;
    item.element = QString::fromUtf8(element);
    item.kind = GrammarItemKind::Columns;
    item.firstColumn = first;
    item.lastColumn = last;
    return item;
}

GrammarItem columnsFrom(const char* element, int first)
{
    GrammarItem item = columns(element, first, first);
    item.toEndOfLine = true;
    return item;
}

} // namespace chrono_compare::grammar_building
