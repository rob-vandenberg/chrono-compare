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

#include "line_aligner.h"

#include "line_matchers.h"
#include "line_similarity.h"

#include <QSet>

#include <algorithm>
#include <climits>

// --- Version ------------------------------------------------------------
// line_aligner.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

// How many pairs of lines closeness matching may look at in one comparison.
constexpr qint64 similarityBudget = 1000000;

// The lines of one side that take part: the isolated ones do not.
struct SideLines
{
    std::vector<int> lines;
    std::vector<QString> keys;
    std::vector<int> numbers;
    std::vector<int> weights;
};

class Aligner
{
public:
    Aligner(const ComparedText &left, const ComparedText &right, const LineClassifier &classifier,
            const AlignmentSettings &settings, const CompareControl &control)
        : m_left(left), m_right(right), m_classifier(classifier), m_settings(settings), m_control(control)
    {
    }

    std::vector<LinePair> run(const LineStretch &stretch, const AlignmentConstraints &constraints)
    {
        const QList<ManualAlignment> fixed = effectiveAlignments(constraints, stretch);
        for (const IsolatedLines &isolated : constraints.isolated) {
            const int count = isolated.side == CompareSide::Left ? m_left.count() : m_right.count();
            QSet<int> &lines = isolated.side == CompareSide::Left ? m_isolatedLeft : m_isolatedRight;
            const int last = int(std::min<qint64>(count, qint64(isolated.firstLine) + isolated.count));
            for (int line = std::max(0, isolated.firstLine); line < last; ++line)
                lines.insert(line);
        }
        if (m_settings.method != AlignmentMethod::Unaligned) {
            m_lineTotal = std::max(1, stretch.left1 - stretch.left0 + stretch.right1 - stretch.right0);
            loadSide(m_leftSide, m_left, m_isolatedLeft, CompareSide::Left, stretch.left0, stretch.left1);
            loadSide(m_rightSide, m_right, m_isolatedRight, CompareSide::Right, stretch.right0, stretch.right1);
        }
        LineStretch part = stretch;
        for (const ManualAlignment &alignment : fixed) {
            part.left1 = alignment.left;
            part.right1 = alignment.right;
            alignPart(part);
            addPair(alignment.left, alignment.right, part);
        }
        part.left1 = stretch.left1;
        part.right1 = stretch.right1;
        alignPart(part);
        return std::move(m_rows);
    }

private:
    void loadSide(SideLines &side, const ComparedText &text, const QSet<int> &isolated, CompareSide which,
                  int first, int last)
    {
        for (int line = first; line < last; ++line) {
            if ((m_linesRead++ & 255) == 0)
                reportProgress(m_control, int(30 * m_linesRead / m_lineTotal));
            if (isolated.contains(line))
                continue;
            const QString key = m_classifier.key(text.lines.at(line), text.elementRanges(line), which,
                                                 m_classifier.hasReplacements());
            // A blank line or a lone bracket says little about where it belongs.
            const int letters = int(std::ranges::count_if(key, [](QChar c) { return c.isLetterOrNumber(); }));
            const int weight = (letters > 0 ? 4 : 1) + 4 * std::clamp(text.weight(line), 0, 10000);
            side.lines.push_back(line);
            const int newNumber = int(m_numbers.size());
            side.numbers.push_back(m_numbers.value(key, newNumber));
            if (side.numbers.back() == newNumber)
                m_numbers.insert(key, newNumber);
            side.keys.push_back(key);
            side.weights.push_back(weight);
        }
    }

    // Moves `part` on past a pair of lines, with the lines before it on each
    // side that are beside nothing.
    void addPair(int left, int right, LineStretch &part)
    {
        for (; part.left0 < left; ++part.left0)
            m_rows.push_back({part.left0, -1});
        for (; part.right0 < right; ++part.right0)
            m_rows.push_back({-1, part.right0});
        m_rows.push_back({left, right});
        part.left0 = left + 1;
        part.right0 = right + 1;
    }

    void finishPart(LineStretch &part)
    {
        for (; part.left0 < part.left1; ++part.left0)
            m_rows.push_back({part.left0, -1});
        for (; part.right0 < part.right1; ++part.right0)
            m_rows.push_back({-1, part.right0});
    }

    void alignPart(LineStretch &part)
    {
        if (m_settings.method == AlignmentMethod::Unaligned)
            alignByPosition(part);
        else
            alignByContent(part);
        finishPart(part);
    }

    void alignByPosition(LineStretch &part)
    {
        int left = part.left0;
        int right = part.right0;
        for (;; ++left, ++right) {
            while (left < part.left1 && m_isolatedLeft.contains(left))
                ++left;
            while (right < part.right1 && m_isolatedRight.contains(right))
                ++right;
            if (left >= part.left1 || right >= part.right1)
                return;
            addPair(left, right, part);
        }
    }

    void alignByContent(LineStretch &part)
    {
        const auto position = [](const SideLines &side, int line) {
            return std::ranges::lower_bound(side.lines, line) - side.lines.begin();
        };
        const size_t left0 = size_t(position(m_leftSide, part.left0));
        const size_t left1 = size_t(position(m_leftSide, part.left1));
        const size_t right0 = size_t(position(m_rightSide, part.right0));
        const size_t right1 = size_t(position(m_rightSide, part.right1));
        const LineNumbers numbers{std::span<const int>(m_leftSide.numbers).subspan(left0, left1 - left0),
                                  std::span<const int>(m_rightSide.numbers).subspan(right0, right1 - right0),
                                  std::span<const int>(m_leftSide.weights).subspan(left0, left1 - left0)};
        std::vector<MatchBlock> matches;
        switch (m_settings.method) {
        case AlignmentMethod::Myers:
            matches = matchMyers(numbers, m_control);
            break;
        case AlignmentMethod::Patience:
            matches = matchPatience(numbers, m_control);
            break;
        default:
            matches = matchStandard(numbers, m_settings.skewTolerance, m_control);
        }
        placeGaps(matches, numbers, [&](bool onLeft, qint64 first, qint64 last) {
            const std::vector<int> &lines = onLeft ? m_leftSide.lines : m_rightSide.lines;
            const size_t start = onLeft ? left0 : right0;
            return gapScore(onLeft ? m_left : m_right, lines, start + size_t(first), start + size_t(last));
        });
        size_t left = left0;
        size_t right = right0;
        for (const MatchBlock &match : matches) {
            const size_t nextLeft = left0 + size_t(match.left);
            const size_t nextRight = right0 + size_t(match.right);
            alignGap(left, nextLeft, right, nextRight, part);
            addPair(m_leftSide.lines[nextLeft], m_rightSide.lines[nextRight], part);
            left = nextLeft + 1;
            right = nextRight + 1;
        }
        alignGap(left, left1, right, right1, part);
    }

    // People insert whole blocks: with the blank line behind or before them,
    // from the outermost indentation.
    static int gapScore(const ComparedText &text, const std::vector<int> &lines, size_t first, size_t last)
    {
        const auto indentOf = [&](size_t index) {
            const QString &line = text.lines.at(lines[index]);
            const auto start = std::ranges::find_if(line, [](QChar c) { return !c.isSpace(); });
            return start == line.end() ? -1 : int(start - line.begin());
        };
        int score = -std::min(400, indentOf(first));
        if (indentOf(last - 1) < 0)
            score += 1000;
        else if (first > 0 && indentOf(first - 1) < 0)
            score += 500;
        return score;
    }

    // Lines that match nothing: changed lines beside each other.
    void alignGap(size_t left0, size_t left1, size_t right0, size_t right1, LineStretch &part)
    {
        if (m_settings.neverAlignDifferences || left0 == left1 || right0 == right1)
            return;
        std::vector<MatchBlock> similar;
        const bool single = left1 - left0 == 1 && right1 - right0 == 1;
        const bool standard = m_settings.method == AlignmentMethod::Standard;
        if (m_settings.closenessMatching && m_settings.method != AlignmentMethod::Myers && !single) {
            const std::vector<QString> leftKeys(m_leftSide.keys.begin() + qsizetype(left0),
                                                m_leftSide.keys.begin() + qsizetype(left1));
            const std::vector<QString> rightKeys(m_rightSide.keys.begin() + qsizetype(right0),
                                                 m_rightSide.keys.begin() + qsizetype(right1));
            similar = matchSimilarLines(leftKeys, rightKeys, standard ? m_settings.skewTolerance : INT_MAX,
                                        m_similarityBudget, m_control);
        }
        size_t left = left0;
        size_t right = right0;
        const auto inOrder = [&](size_t leftEnd, size_t rightEnd) {
            for (; left < leftEnd && right < rightEnd; ++left, ++right)
                addPair(m_leftSide.lines[left], m_rightSide.lines[right], part);
            left = leftEnd;
            right = rightEnd;
        };
        for (const MatchBlock &match : similar) {
            inOrder(left0 + size_t(match.left), right0 + size_t(match.right));
            inOrder(left + 1, right + 1);
        }
        inOrder(left1, right1);
    }

    const ComparedText &m_left;
    const ComparedText &m_right;
    const LineClassifier &m_classifier;
    const AlignmentSettings &m_settings;
    const CompareControl &m_control;
    QSet<int> m_isolatedLeft;
    QSet<int> m_isolatedRight;
    SideLines m_leftSide;
    SideLines m_rightSide;
    QHash<QString, int> m_numbers;
    std::vector<LinePair> m_rows;
    qint64 m_similarityBudget = similarityBudget;
    qint64 m_linesRead = 0;
    qint64 m_lineTotal = 1;
};

} // namespace

QList<ManualAlignment> effectiveAlignments(const AlignmentConstraints &constraints, const LineStretch &stretch)
{
    QList<ManualAlignment> result;
    for (qsizetype i = constraints.alignments.size() - 1; i >= 0; --i) {
        const ManualAlignment &candidate = constraints.alignments.at(i);
        if (candidate.left < stretch.left0 || candidate.left >= stretch.left1 || candidate.right < stretch.right0
            || candidate.right >= stretch.right1)
            continue;
        const bool crosses = std::ranges::any_of(result, [&](const ManualAlignment &kept) {
            return (kept.left <= candidate.left) != (kept.right <= candidate.right)
                   || (kept.left < candidate.left) != (kept.right < candidate.right);
        });
        if (!crosses && !std::ranges::any_of(result, [&](const ManualAlignment &kept) {
                return kept.left == candidate.left;
            }))
            result.append(candidate);
    }
    std::ranges::sort(result, {}, &ManualAlignment::left);
    return result;
}

std::vector<LinePair> alignLines(const ComparedText &left, const ComparedText &right, const LineStretch &stretch,
                                 const LineClassifier &classifier, const AlignmentSettings &settings,
                                 const AlignmentConstraints &constraints, const CompareControl &control)
{
    return Aligner(left, right, classifier, settings, control).run(stretch, constraints);
}

} // namespace chrono_compare
