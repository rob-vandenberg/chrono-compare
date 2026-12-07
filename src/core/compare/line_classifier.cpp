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

#include "line_classifier.h"

// --- Version ------------------------------------------------------------
// line_classifier.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

// "$1" and "\1" in the text to replace with stand for what a group found.
QString expanded(const QString &replaceWith, const QRegularExpressionMatch &match)
{
    QString result;
    for (qsizetype i = 0; i < replaceWith.size(); ++i) {
        const QChar c = replaceWith.at(i);
        if ((c == u'$' || c == u'\\') && i + 1 < replaceWith.size()) {
            const QChar next = replaceWith.at(i + 1);
            if (next.unicode() >= u'0' && next.unicode() <= u'9') {
                result += match.captured(next.unicode() - u'0');
                ++i;
                continue;
            }
            if (next == c) {
                result += c;
                ++i;
                continue;
            }
        }
        result += c;
    }
    return result;
}

} // namespace

LineClassifier::LineClassifier(const ImportanceSettings &importance, const QList<TextReplacement> &replacements)
    : m_importance(importance)
{
    for (const TextReplacement &replacement : replacements) {
        if (replacement.find.isEmpty())
            continue;
        QString pattern = replacement.regularExpression ? replacement.find
                                                        : QRegularExpression::escape(replacement.find);
        if (replacement.wholeWords)
            pattern = QStringLiteral("(?<!\\w)(?:%1)(?!\\w)").arg(pattern);
        QRegularExpression::PatternOptions options = QRegularExpression::UseUnicodePropertiesOption;
        if (!replacement.matchCase)
            options |= QRegularExpression::CaseInsensitiveOption;
        const QRegularExpression expression(pattern, options);
        if (!expression.isValid())
            continue;
        m_rules.push_back({expression, replacement.replaceWith, replacement.regularExpression, replacement.side});
    }
}

// The leftmost match is replaced first, the earlier rule on a tie; replaced
// text is not searched again.
std::vector<LineClassifier::Piece> LineClassifier::pieces(const QString &line, CompareSide side) const
{
    std::vector<Piece> result;
    std::vector<QRegularExpressionMatch> next(m_rules.size());
    for (size_t i = 0; i < m_rules.size(); ++i)
        next[i] = m_rules[i].expression.match(line);
    qsizetype position = 0;
    for (;;) {
        int best = -1;
        for (size_t i = 0; i < m_rules.size(); ++i) {
            while (next[i].hasMatch() && (next[i].capturedStart() < position || next[i].capturedLength() == 0)) {
                const qsizetype from = std::max(position, next[i].capturedStart() + 1);
                next[i] = from > line.size() ? QRegularExpressionMatch() : m_rules[i].expression.match(line, from);
            }
            if (next[i].hasMatch()
                && (best < 0 || next[i].capturedStart() < next[size_t(best)].capturedStart()))
                best = int(i);
        }
        if (best < 0)
            return result;
        const Rule &rule = m_rules[size_t(best)];
        const QRegularExpressionMatch &match = next[size_t(best)];
        const bool onItsSide = rule.side == ReplacementSide::Either
                               || (rule.side == ReplacementSide::Left) == (side == CompareSide::Left);
        const QString text = rule.isExpression ? expanded(rule.replaceWith, match) : rule.replaceWith;
        position = match.capturedEnd();
        // Text replaced by nothing leaves nothing to judge on the other side.
        if (onItsSide || !text.isEmpty())
            result.push_back({int(match.capturedStart()), int(match.capturedLength()), text, onItsSide});
    }
}

template<typename Visitor>
void LineClassifier::walk(const QString &line, const QList<ElementRange> &elements,
                          const std::vector<Piece> &pieces, Visitor visit) const
{
    const int size = int(line.size());
    int leadingEnd = 0;
    while (leadingEnd < size && line.at(leadingEnd).isSpace())
        ++leadingEnd;
    int trailingStart = size;
    while (trailingStart > leadingEnd && line.at(trailingStart - 1).isSpace())
        --trailingStart;

    qsizetype element = 0;
    size_t piece = 0;
    for (int i = 0; i < size;) {
        while (element < elements.size() && elements.at(element).start + elements.at(element).length <= i)
            ++element;
        ElementImportance found{m_importance.everythingElse, m_importance.characterCase};
        bool inElement = false;
        if (element < elements.size() && elements.at(element).start <= i) {
            found = m_importance.elements.value(elements.at(element).element, ElementImportance());
            inElement = true;
        }
        const auto importantAt = [&](QChar c) {
            if (inElement && !found.important)
                return false;
            if (c.isSpace()) {
                if (i < leadingEnd)
                    return m_importance.leadingWhitespace;
                if (i >= trailingStart)
                    return m_importance.trailingWhitespace;
                return inElement || m_importance.embeddedWhitespace;
            }
            return found.important;
        };
        const auto compared = [&](QChar c) { return found.caseSensitive ? c.unicode() : c.toCaseFolded().unicode(); };

        if (piece < pieces.size() && pieces[piece].start == i) {
            const Piece &replaced = pieces[piece];
            for (QChar c : replaced.text)
                visit(compared(c), importantAt(c), replaced.start, replaced.length, int(piece));
            // Text replaced by nothing is still there to be shown.
            if (replaced.text.isEmpty())
                visit(u'\0', false, replaced.start, replaced.length, int(piece));
            i += replaced.length;
            ++piece;
            continue;
        }
        const QChar c = line.at(i);
        visit(compared(c), importantAt(c), i, 1, -1);
        ++i;
    }
}

QString LineClassifier::key(const QString &line, const QList<ElementRange> &elements, CompareSide side,
                            bool replace) const
{
    QString result;
    result.reserve(line.size());
    const bool columns = m_importance.columnBasedData;
    walk(line, elements, replace ? pieces(line, side) : std::vector<Piece>(),
         [&](char16_t compared, bool important, int, int, int) {
             if (important)
                 result += QChar(compared);
             else if (columns)
                 result += QChar(u'\0'); // keeps the column of what follows
         });
    while (columns && result.endsWith(QChar(u'\0')))
        result.chop(1);
    return result;
}

LineCharacters LineClassifier::characters(const QString &line, const QList<ElementRange> &elements,
                                          CompareSide side, bool replace) const
{
    LineCharacters result;
    const std::vector<Piece> found = replace ? pieces(line, side) : std::vector<Piece>();
    for (const Piece &piece : found)
        result.replacements.push_back({line.sliced(piece.start, piece.length), piece.onItsSide});
    result.characters.reserve(size_t(line.size()));
    walk(line, elements, found, [&](char16_t compared, bool important, int start, int length, int replacement) {
        result.characters.push_back({compared, important, start, length, replacement});
    });
    return result;
}

} // namespace chrono_compare
