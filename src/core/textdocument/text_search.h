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

#include <QRegularExpression>
#include <QString>

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// text_search.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: The first match of a line
// v0.0.8: Initial release

namespace chrono_compare {

class TextDocument;

struct SearchOptions
{
    QString text;
    bool regularExpression = false;
    bool matchCase = false;
    bool wholeWords = false;
    bool wrap = true;
};

struct SearchMatch
{
    TextRange range;
    bool wrapped = false; // found after going on at the other end
};

// Searches a document line by line, as the search of the person is described.
class TextSearch
{
public:
    // Which lines take part; none given means all of them.
    using LineFilter = std::function<bool(int line)>;

    explicit TextSearch(const SearchOptions& options, LineFilter filter = {});

    // False: nothing to search for, or the expression is wrong.
    bool isValid() const;
    QString errorText() const;

    // The first match that starts at `from` or after, and the last one that
    // ends at `from` or before. A match without any text at `from` is passed over.
    std::optional<SearchMatch> next(const TextDocument& document, TextPosition from) const;
    std::optional<SearchMatch> previous(const TextDocument& document, TextPosition from) const;

    bool matches(const QString& line) const;
    // Where the first match of a line starts; -1 when there is none.
    int firstMatch(const QString& line) const;
    // Whether the range is exactly a match; what it is replaced by, with the
    // groups of a regular expression filled in.
    std::optional<QString> replacementAt(const TextDocument& document, const TextRange& range,
                                         const QString& replaceWith) const;
    // Replaces every match as one undo step; returns how many there were.
    int replaceAll(TextDocument& document, const QString& replaceWith) const;

private:
    std::optional<TextRange> firstInLine(const QString& text, int line, int from, bool allowEmptyAtStart) const;
    std::optional<TextRange> lastInLine(const QString& text, int line, int before) const;
    QString expanded(const QRegularExpressionMatch& match, const QString& replaceWith) const;
    bool takesPart(int line) const { return !m_filter || m_filter(line); }

    SearchOptions m_options;
    LineFilter m_filter;
    QRegularExpression m_expression;
};

} // namespace chrono_compare
