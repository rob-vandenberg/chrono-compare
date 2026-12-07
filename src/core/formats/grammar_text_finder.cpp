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

#include "formats/grammar_text_finder.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// grammar_text_finder.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

char16_t folded(QChar character)
{
    return character.toCaseFolded().unicode();
}

bool isWordCharacter(QChar character)
{
    return character.isLetterOrNumber() || character == QLatin1Char('_');
}

bool splitsPair(const QString& line, qsizetype index)
{
    return index > 0 && index < line.size() && line[index].isLowSurrogate() && line[index - 1].isHighSurrogate();
}

} // namespace

GrammarTextFinder::GrammarTextFinder(const QStringList& texts, bool regularExpression, bool matchCase, Words words)
    : m_matchCase(matchCase), m_wholeWords(words == Words::Whole)
{
    for (const QString& text : texts) {
        if (text.isEmpty()) {
            continue;
        }
        if (regularExpression) {
            const auto options = QRegularExpression::UseUnicodePropertiesOption
                                 | (matchCase ? QRegularExpression::NoPatternOption
                                              : QRegularExpression::CaseInsensitiveOption);
            QRegularExpression expression(text, options);
            if (expression.isValid()) {
                expression.optimize();
                m_expressions.append(expression);
            }
        } else {
            m_tokens[matchCase ? text[0].unicode() : folded(text[0])].append(text);
        }
    }
    for (QStringList& tokens : m_tokens) {
        std::sort(tokens.begin(), tokens.end(),
                  [](const QString& left, const QString& right) { return left.size() > right.size(); });
    }
}

GrammarFoundText GrammarTextFinder::findToken(const QString& line, qsizetype from) const
{
    const QStringView view(line);
    for (qsizetype start = from; start < line.size(); ++start) {
        const auto tokens = m_tokens.constFind(m_matchCase ? line[start].unicode() : folded(line[start]));
        if (tokens == m_tokens.constEnd()) {
            continue;
        }
        for (const QString& token : *tokens) {
            if (!view.mid(start).startsWith(token, m_matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive)) {
                continue;
            }
            const qsizetype end = start + token.size();
            if (m_wholeWords
                && ((isWordCharacter(token.front()) && start > 0 && isWordCharacter(line[start - 1]))
                    || (isWordCharacter(token.back()) && end < line.size() && isWordCharacter(line[end])))) {
                continue;
            }
            return {start, token.size()};
        }
    }
    return {};
}

GrammarFoundText GrammarTextFinder::find(const QString& line, qsizetype from) const
{
    GrammarFoundText best;
    if (!m_tokens.isEmpty()) {
        best = findToken(line, from);
    }
    for (const QRegularExpression& expression : m_expressions) {
        qsizetype start = splitsPair(line, from) ? from + 1 : from;
        while (start <= line.size()) {
            const QRegularExpressionMatch match = expression.match(
                line, start, QRegularExpression::NormalMatch, QRegularExpression::DontCheckSubjectStringMatchOption);
            if (!match.hasMatch()) {
                break;
            }
            if (match.capturedLength() > 0) {
                if (!best.found() || match.capturedStart() < best.start) {
                    best = {match.capturedStart(), match.capturedLength()};
                }
                break;
            }
            start = match.capturedStart() + 1;
            if (splitsPair(line, start)) {
                ++start;
            }
        }
    }
    return best;
}

QString readableByGrammar(const QString& line)
{
    QString result = line;
    for (qsizetype index = 0; index < line.size(); ++index) {
        if (!line[index].isSurrogate()) {
            continue;
        }
        if (line[index].isHighSurrogate() && index + 1 < line.size() && line[index + 1].isLowSurrogate()) {
            ++index;
        } else {
            result[index] = QChar(QChar::ReplacementCharacter);
        }
    }
    return result;
}

} // namespace chrono_compare
