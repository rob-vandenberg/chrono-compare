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

#include "line_detail.h"

#include "sequence_matcher.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// line_detail.cpp 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: A type named apart from the one of the grammars
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

constexpr int maximumTokenDepth = 1000;

// The characters of one side, with the indexes of the important ones.
struct Side
{
    const QString &text;
    LineCharacters line;
    std::vector<int> important;

    const LineCharacter &at(int index) const { return line.characters[size_t(index)]; }
    int count() const { return int(line.characters.size()); }
    QString compared() const
    {
        QString result;
        for (int index : important)
            result += QChar(at(index).compared);
        return result;
    }
    // The original text of the characters from `first` to before `last`.
    int startOf(int index) const { return index < count() ? at(index).start : int(text.size()); }
    int endOf(int last) const { return last > 0 ? at(last - 1).start + at(last - 1).length : 0; }
    QStringView original(int first, int last) const
    {
        return first < last ? QStringView(text).sliced(startOf(first), endOf(last) - startOf(first)) : QStringView();
    }
    const AppliedReplacement *replacement(int index) const
    {
        const int number = at(index).replacement;
        return number < 0 ? nullptr : &line.replacements[size_t(number)];
    }
};

Side sideOf(const LineClassifier &classifier, const ComparedLine &line, CompareSide side, bool replace)
{
    Side result{line.text, classifier.characters(line.text, line.elements, side, replace), {}};
    for (int i = 0; i < result.count(); ++i) {
        if (result.at(i).important)
            result.important.push_back(i);
    }
    return result;
}

struct Pair
{
    int left;
    int right;
};

struct Token
{
    int first; // index among the important characters
    int length;
};

// Words, runs of whitespace, and every other character by itself.
std::vector<Token> tokensOf(const Side &side)
{
    const auto kindOf = [](char16_t unit) {
        const QChar c(unit);
        return c.isLetterOrNumber() || c == u'_' || c.isSurrogate() || c.isMark() ? 1 : c.isSpace() ? 2 : 0;
    };
    std::vector<Token> tokens;
    int lastKind = 0;
    for (int i = 0; i < int(side.important.size()); ++i) {
        const int index = side.important[size_t(i)];
        const int kind = kindOf(side.at(index).compared);
        const bool follows = i > 0 && side.important[size_t(i - 1)] + 1 == index;
        if (follows && kind != 0 && kind == lastKind)
            ++tokens.back().length;
        else
            tokens.push_back({i, 1});
        lastKind = kind;
    }
    return tokens;
}

// Characters that are equal at the start and the end of two stretches of
// important characters.
void matchEnds(const Side &left, const Side &right, int left0, int left1, int right0, int right1,
               std::vector<Pair> &pairs)
{
    const auto l = [&](int i) { return left.at(left.important[size_t(i)]).compared; };
    const auto r = [&](int i) { return right.at(right.important[size_t(i)]).compared; };
    int prefix = 0;
    while (left0 + prefix < left1 && right0 + prefix < right1 && l(left0 + prefix) == r(right0 + prefix))
        ++prefix;
    // Half of a character outside the basic plane is not a match.
    if (prefix > 0 && QChar::isHighSurrogate(l(left0 + prefix - 1))
        && (left0 + prefix < left1 || right0 + prefix < right1))
        --prefix;
    for (int i = 0; i < prefix; ++i)
        pairs.push_back({left0 + i, right0 + i});
    int suffix = 0;
    while (left1 - suffix > left0 + prefix && right1 - suffix > right0 + prefix
           && l(left1 - 1 - suffix) == r(right1 - 1 - suffix))
        ++suffix;
    if (suffix > 0 && QChar::isLowSurrogate(l(left1 - suffix)))
        --suffix;
    for (int i = suffix; i > 0; --i)
        pairs.push_back({left1 - i, right1 - i});
}

// Which important characters of the two lines belong together.
std::vector<Pair> matchedCharacters(const Side &left, const Side &right)
{
    std::vector<Pair> pairs;
    const std::vector<Token> leftTokens = tokensOf(left);
    const std::vector<Token> rightTokens = tokensOf(right);
    QHash<QString, int> numbers;
    const auto numbersOf = [&](const Side &side, const std::vector<Token> &tokens) {
        std::vector<int> result;
        for (const Token &token : tokens) {
            QString text;
            for (int i = 0; i < token.length; ++i)
                text += QChar(side.at(side.important[size_t(token.first + i)]).compared);
            const int newNumber = int(numbers.size());
            result.push_back(numbers.value(text, newNumber));
            if (result.back() == newNumber)
                numbers.insert(text, newNumber);
        }
        return result;
    };
    const std::vector<int> leftIds = numbersOf(left, leftTokens);
    const std::vector<int> rightIds = numbersOf(right, rightTokens);
    const auto startOf = [](const Side &side, const std::vector<Token> &tokens, qint64 index) {
        return index < qint64(tokens.size()) ? tokens[size_t(index)].first : int(side.important.size());
    };
    qint64 leftToken = 0;
    qint64 rightToken = 0;
    const auto matchGap = [&](qint64 leftEnd, qint64 rightEnd) {
        matchEnds(left, right, startOf(left, leftTokens, leftToken), startOf(left, leftTokens, leftEnd),
                  startOf(right, rightTokens, rightToken), startOf(right, rightTokens, rightEnd), pairs);
    };
    for (const MatchBlock &block : myersMatches(leftIds, rightIds, maximumTokenDepth, CompareControl())) {
        matchGap(block.left, block.right);
        for (qint64 i = 0; i < block.length; ++i) {
            const Token &l = leftTokens[size_t(block.left + i)];
            const Token &r = rightTokens[size_t(block.right + i)];
            for (int k = 0; k < l.length; ++k)
                pairs.push_back({l.first + k, r.first + k});
        }
        leftToken = block.left + block.length;
        rightToken = block.right + block.length;
    }
    matchGap(qint64(leftTokens.size()), qint64(rightTokens.size()));
    return pairs;
}

class DifferenceCollector
{
public:
    DifferenceCollector(const Side &left, const Side &right) : m_left(left), m_right(right) {}

    QList<LineDifference> takeResult() { return std::move(m_result); }

    void add(int left0, int left1, int right0, int right1, DifferenceKind kind, bool replacement)
    {
        LineDifference next{m_left.startOf(left0), 0, m_right.startOf(right0), 0, kind, replacement};
        if (left0 < left1)
            next.leftLength = m_left.endOf(left1) - next.leftStart;
        if (right0 < right1)
            next.rightLength = m_right.endOf(right1) - next.rightStart;
        if (!m_result.isEmpty()) {
            LineDifference &last = m_result.last();
            // The parts of one replacement overlap; they are one difference.
            if (last.kind == kind && last.replacement == replacement
                && last.leftStart + last.leftLength >= next.leftStart
                && last.rightStart + last.rightLength >= next.rightStart) {
                last.leftLength = std::max(last.leftStart + last.leftLength, next.leftStart + next.leftLength)
                                  - last.leftStart;
                last.rightLength = std::max(last.rightStart + last.rightLength, next.rightStart + next.rightLength)
                                   - last.rightStart;
                return;
            }
        }
        m_result.append(next);
    }

    // Two characters that count as equal: the same, or an unimportant change.
    void addMatched(int l, int r)
    {
        const AppliedReplacement *left = m_left.replacement(l);
        const AppliedReplacement *right = m_right.replacement(r);
        if (!left && !right) {
            if (m_left.original(l, l + 1) != m_right.original(r, r + 1))
                add(l, l + 1, r, r + 1, DifferenceKind::Unimportant, false);
            return;
        }
        if (left && right && left->original == right->original)
            return;
        const bool allowed = (!left || left->onItsSide) && (!right || right->onItsSide);
        add(l, l + 1, r, r + 1, allowed ? DifferenceKind::Unimportant : DifferenceKind::Important, allowed);
    }

    // A stretch without matches: unimportant text, changed text, or both.
    void addGap(int left0, int left1, int right0, int right1)
    {
        int l = left0;
        int r = right0;
        while (l < left1 || r < right1) {
            const bool important = l < left1 ? m_left.at(l).important : m_right.at(r).important;
            int lEnd = l;
            while (lEnd < left1 && m_left.at(lEnd).important == important)
                ++lEnd;
            int rEnd = r;
            while (rEnd < right1 && m_right.at(rEnd).important == important)
                ++rEnd;
            if (important || l == lEnd || r == rEnd) {
                addRun(l, lEnd, r, rEnd, important);
            } else if (m_left.original(l, lEnd) != m_right.original(r, rEnd)) {
                int a0 = l, a1 = lEnd, b0 = r, b1 = rEnd;
                while (a0 < a1 && b0 < b1 && m_left.original(a0, a0 + 1) == m_right.original(b0, b0 + 1)) {
                    ++a0;
                    ++b0;
                }
                while (a0 < a1 && b0 < b1 && m_left.original(a1 - 1, a1) == m_right.original(b1 - 1, b1)) {
                    --a1;
                    --b1;
                }
                addRun(a0, a1, b0, b1, false);
            }
            l = lEnd;
            r = rEnd;
        }
    }

private:
    void addRun(int left0, int left1, int right0, int right1, bool important)
    {
        bool replaced = false;
        for (int i = left0; i < left1; ++i)
            replaced = replaced || m_left.replacement(i);
        for (int i = right0; i < right1; ++i)
            replaced = replaced || m_right.replacement(i);
        add(left0, left1, right0, right1, important ? DifferenceKind::Important : DifferenceKind::Unimportant,
            replaced && !important);
    }

    const Side &m_left;
    const Side &m_right;
    QList<LineDifference> m_result;
};

// Every character against the one in the same column.
QList<LineDifference> columnDifferences(const Side &left, const Side &right)
{
    DifferenceCollector collector(left, right);
    const int count = std::max(left.count(), right.count());
    for (int i = 0; i < count; ++i) {
        const bool hasLeft = i < left.count();
        const bool hasRight = i < right.count();
        const bool leftImportant = hasLeft && left.at(i).important;
        const bool rightImportant = hasRight && right.at(i).important;
        if (hasLeft && hasRight && leftImportant && rightImportant && left.at(i).compared == right.at(i).compared) {
            collector.addMatched(i, i);
        } else if (hasLeft && hasRight && left.original(i, i + 1) == right.original(i, i + 1)) {
            continue;
        } else {
            collector.add(std::min(i, left.count()), std::min(i + 1, left.count()), std::min(i, right.count()),
                          std::min(i + 1, right.count()),
                          leftImportant || rightImportant ? DifferenceKind::Important : DifferenceKind::Unimportant,
                          false);
        }
    }
    return collector.takeResult();
}

QList<LineDifference> differences(const LineClassifier &classifier, const ComparedLine &leftLine,
                                  const ComparedLine &rightLine, bool replace)
{
    const Side left = sideOf(classifier, leftLine, CompareSide::Left, replace);
    const Side right = sideOf(classifier, rightLine, CompareSide::Right, replace);
    if (classifier.importance().columnBasedData)
        return columnDifferences(left, right);

    std::vector<Pair> pairs;
    if (left.compared() == right.compared()) {
        for (int i = 0; i < int(left.important.size()); ++i)
            pairs.push_back({i, i});
    } else {
        pairs = matchedCharacters(left, right);
    }
    DifferenceCollector collector(left, right);
    int l = 0;
    int r = 0;
    for (const Pair &pair : pairs) {
        const int nextLeft = left.important[size_t(pair.left)];
        const int nextRight = right.important[size_t(pair.right)];
        collector.addGap(l, nextLeft, r, nextRight);
        collector.addMatched(nextLeft, nextRight);
        l = nextLeft + 1;
        r = nextRight + 1;
    }
    collector.addGap(l, left.count(), r, right.count());
    return collector.takeResult();
}

QString keyOf(const LineClassifier &classifier, const ComparedLine &line, CompareSide side, bool replace)
{
    return classifier.key(line.text, line.elements, side, replace);
}

} // namespace

LineVerdict compareLines(const LineClassifier &classifier, const ComparedLine &left, const ComparedLine &right)
{
    if (left.text == right.text)
        return {};
    if (keyOf(classifier, left, CompareSide::Left, false) == keyOf(classifier, right, CompareSide::Right, false))
        return {DifferenceKind::Unimportant, false};
    LineVerdict verdict{DifferenceKind::Important, false};
    if (classifier.hasReplacements()
        && keyOf(classifier, left, CompareSide::Left, true) == keyOf(classifier, right, CompareSide::Right, true)) {
        verdict.kind = DifferenceKind::Unimportant;
        for (const LineDifference &difference : differences(classifier, left, right, true)) {
            verdict.kind = std::max(verdict.kind, difference.kind);
            verdict.replacement = verdict.replacement || difference.replacement;
        }
    }
    return verdict;
}

QList<LineDifference> lineDifferences(const LineClassifier &classifier, const ComparedLine &left,
                                      const ComparedLine &right)
{
    if (left.text == right.text)
        return {};
    const bool replace = classifier.hasReplacements()
                         && keyOf(classifier, left, CompareSide::Left, false)
                                != keyOf(classifier, right, CompareSide::Right, false);
    return differences(classifier, left, right, replace);
}

} // namespace chrono_compare
