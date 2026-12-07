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

#include "textdocument/line_columns.h"

#include <QTextBoundaryFinder>

#include <algorithm>

// --- Version ------------------------------------------------------------
// line_columns.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

// Longer clusters than this are stepped through in pieces, so that a very long
// line stays fast.
constexpr int clusterWindow = 64;

enum class CharacterClass { Space, Word, Sign };

CharacterClass classOf(QChar character)
{
    if (character.isSpace()) {
        return CharacterClass::Space;
    }
    const bool word = character.isLetterOrNumber() || character.isMark() || character.isSurrogate()
                      || character == QLatin1Char('_');
    return word ? CharacterClass::Word : CharacterClass::Sign;
}

bool isSimple(QChar character)
{
    return character.unicode() < 0x300;
}

} // namespace

int nextCharacter(const QString& line, int column)
{
    const int length = int(line.size());
    if (column + 1 >= length) {
        return length;
    }
    if (isSimple(line.at(column)) && isSimple(line.at(column + 1))) {
        return column + 1;
    }
    const QString window = line.mid(column, clusterWindow);
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, window);
    const auto next = finder.toNextBoundary();
    return next > 0 ? column + int(next) : column + 1;
}

int previousCharacter(const QString& line, int column)
{
    column = std::min(column, int(line.size()));
    if (column <= 1) {
        return 0;
    }
    if (isSimple(line.at(column - 1)) && isSimple(line.at(column - 2))) {
        return column - 1;
    }
    const int start = std::max(0, column - clusterWindow);
    const QString window = line.mid(start, column - start);
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, window);
    finder.toEnd();
    const auto previous = finder.toPreviousBoundary();
    return previous >= 0 ? start + int(previous) : column - 1;
}

int nextWordStart(const QString& line, int column)
{
    const int length = int(line.size());
    int position = wordEnd(line, column);
    while (position < length && line.at(position).isSpace()) {
        ++position;
    }
    return position;
}

int previousWordStart(const QString& line, int column)
{
    int position = std::min(column, int(line.size()));
    while (position > 0 && line.at(position - 1).isSpace()) {
        --position;
    }
    return position == 0 ? 0 : wordStart(line, position - 1);
}

int wordStart(const QString& line, int column)
{
    if (column >= line.size()) {
        return int(line.size());
    }
    const CharacterClass wanted = classOf(line.at(column));
    while (column > 0 && classOf(line.at(column - 1)) == wanted) {
        --column;
    }
    return column;
}

int wordEnd(const QString& line, int column)
{
    const int length = int(line.size());
    if (column >= length) {
        return length;
    }
    const CharacterClass wanted = classOf(line.at(column));
    while (column < length && classOf(line.at(column)) == wanted) {
        ++column;
    }
    return column;
}

QString wordAt(const QString& line, int column)
{
    for (const int place : {column, column - 1}) {
        if (place >= 0 && place < line.size() && classOf(line.at(place)) == CharacterClass::Word) {
            const int start = wordStart(line, place);
            return line.mid(start, wordEnd(line, place) - start);
        }
    }
    return {};
}

int indentationEnd(const QString& line)
{
    int column = 0;
    while (column < line.size() && (line.at(column) == QLatin1Char(' ') || line.at(column) == QLatin1Char('\t'))) {
        ++column;
    }
    return column;
}

int displayColumn(const QString& line, int column, int tabStop)
{
    int display = 0;
    const int count = std::min(column, int(line.size()));
    for (int i = 0; i < count; ++i) {
        display += line.at(i) == QLatin1Char('\t') ? tabStop - display % tabStop : 1;
    }
    return display + (column - count);
}

int columnAtDisplay(const QString& line, int wanted, int tabStop)
{
    int display = 0;
    int column = 0;
    while (column < line.size() && display < wanted) {
        display += line.at(column) == QLatin1Char('\t') ? tabStop - display % tabStop : 1;
        ++column;
    }
    return column;
}

} // namespace chrono_compare
