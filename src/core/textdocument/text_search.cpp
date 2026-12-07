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

#include "textdocument/text_search.h"

#include "textdocument/text_document.h"

#include <climits>

// --- Version ------------------------------------------------------------
// text_search.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: The first match of a line
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

QString pattern(const SearchOptions& options)
{
    QString text = options.regularExpression ? options.text : QRegularExpression::escape(options.text);
    if (options.regularExpression) {
        // The documented way to write a null character.
        text.replace(QLatin1String("\\x{F000}"), QLatin1String("\\x00"), Qt::CaseInsensitive);
    }
    return options.wholeWords ? QStringLiteral("(?<!\\w)(?:%1)(?!\\w)").arg(text) : text;
}

} // namespace

TextSearch::TextSearch(const SearchOptions& options, LineFilter filter)
    : m_options(options)
    , m_filter(std::move(filter))
{
    QRegularExpression::PatternOptions patternOptions = QRegularExpression::UseUnicodePropertiesOption;
    if (!options.matchCase) {
        patternOptions |= QRegularExpression::CaseInsensitiveOption;
    }
    m_expression = QRegularExpression(pattern(options), patternOptions);
}

bool TextSearch::isValid() const
{
    return !m_options.text.isEmpty() && m_expression.isValid();
}

QString TextSearch::errorText() const
{
    return m_expression.isValid() ? QString() : m_expression.errorString();
}

bool TextSearch::matches(const QString& line) const
{
    return isValid() && m_expression.match(line).hasMatch();
}

int TextSearch::firstMatch(const QString& line) const
{
    return isValid() ? int(m_expression.match(line).capturedStart()) : -1;
}

std::optional<TextRange> TextSearch::firstInLine(const QString& text, int line, int from, bool allowEmptyAtStart) const
{
    if (from > text.size()) {
        return {};
    }
    QRegularExpressionMatch match = m_expression.match(text, from);
    if (match.hasMatch() && !allowEmptyAtStart && match.capturedLength() == 0 && match.capturedStart() == from) {
        if (from + 1 > text.size()) {
            return {};
        }
        match = m_expression.match(text, from + 1);
    }
    if (!match.hasMatch()) {
        return {};
    }
    return TextRange{{line, int(match.capturedStart())}, {line, int(match.capturedEnd())}};
}

std::optional<TextRange> TextSearch::lastInLine(const QString& text, int line, int before) const
{
    std::optional<TextRange> last;
    auto matches = m_expression.globalMatch(text);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        const bool emptyAtPlace = match.capturedLength() == 0 && match.capturedStart() == before;
        if (match.capturedEnd() > before || emptyAtPlace) {
            break;
        }
        last = TextRange{{line, int(match.capturedStart())}, {line, int(match.capturedEnd())}};
    }
    return last;
}

std::optional<SearchMatch> TextSearch::next(const TextDocument& document, TextPosition from) const
{
    if (!isValid()) {
        return {};
    }
    from = document.clamped(from);
    const int count = document.lineCount();
    for (int step = 0; step <= count; ++step) {
        const int line = from.line + step;
        if (line >= count && !m_options.wrap) {
            break;
        }
        const int here = line % count;
        if (!takesPart(here)) {
            continue;
        }
        if (const auto range = firstInLine(document.line(here), here, step == 0 ? from.column : 0, step != 0)) {
            return SearchMatch{*range, line >= count};
        }
    }
    return {};
}

std::optional<SearchMatch> TextSearch::previous(const TextDocument& document, TextPosition from) const
{
    if (!isValid()) {
        return {};
    }
    from = document.clamped(from);
    const int count = document.lineCount();
    for (int step = 0; step <= count; ++step) {
        const int line = from.line - step;
        if (line < 0 && !m_options.wrap) {
            break;
        }
        const int here = (line + count) % count;
        if (!takesPart(here)) {
            continue;
        }
        if (const auto range = lastInLine(document.line(here), here, step == 0 ? from.column : INT_MAX)) {
            return SearchMatch{*range, line < 0};
        }
    }
    return {};
}

QString TextSearch::expanded(const QRegularExpressionMatch& match, const QString& replaceWith) const
{
    if (!m_options.regularExpression) {
        return replaceWith;
    }
    QString text;
    for (qsizetype i = 0; i < replaceWith.size(); ++i) {
        const QChar character = replaceWith.at(i);
        const QChar next = i + 1 < replaceWith.size() ? replaceWith.at(i + 1) : QChar();
        const bool isEscape = character == QLatin1Char('\\');
        if ((isEscape || character == QLatin1Char('$')) && next >= QLatin1Char('0') && next <= QLatin1Char('9')) {
            text += match.captured(next.digitValue());
            ++i;
        } else if (isEscape && next == QLatin1Char('t')) {
            text += QLatin1Char('\t');
            ++i;
        } else if (isEscape && next == QLatin1Char('\\')) {
            text += next;
            ++i;
        } else {
            text += character;
        }
    }
    return text;
}

std::optional<QString> TextSearch::replacementAt(const TextDocument& document, const TextRange& range,
                                                 const QString& replaceWith) const
{
    if (!isValid() || range.start.line != range.end.line || range.start.line >= document.lineCount()) {
        return {};
    }
    const QRegularExpressionMatch match = m_expression.match(document.line(range.start.line), range.start.column);
    if (!match.hasMatch() || match.capturedStart() != range.start.column || match.capturedEnd() != range.end.column) {
        return {};
    }
    return expanded(match, replaceWith);
}

int TextSearch::replaceAll(TextDocument& document, const QString& replaceWith) const
{
    if (!isValid()) {
        return 0;
    }
    int count = 0;
    int first = -1;
    TextLines lines;      // from the first changed line on
    size_t changedSize = 0; // up to and including the last changed line
    for (int line = 0; line < document.lineCount(); ++line) {
        QString text = document.line(line);
        bool changed = false;
        if (takesPart(line)) {
            QString result;
            qsizetype done = 0;
            auto matches = m_expression.globalMatch(text);
            while (matches.hasNext()) {
                const QRegularExpressionMatch match = matches.next();
                result += QStringView(text).mid(done, match.capturedStart() - done);
                result += expanded(match, replaceWith);
                done = match.capturedEnd();
                changed = true;
                ++count;
            }
            if (changed) {
                result += QStringView(text).mid(done);
                text = result;
            }
        }
        if (changed && first < 0) {
            first = line;
        }
        if (first >= 0) {
            lines.push_back({text, document.ending(line)});
            changedSize = changed ? lines.size() : changedSize;
        }
    }
    if (first >= 0) {
        lines.resize(changedSize);
        document.rewriteLines(first, std::move(lines));
    }
    return count;
}

} // namespace chrono_compare
