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

#include "line_matchers.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

// --- Version ------------------------------------------------------------
// line_matchers.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 smallRangeCells = 40000;

struct Range
{
    int left0, left1, right0, right1;
};

// Myers on one range. Lines that do not occur on the other side can be in no
// match, so they are taken out first; this leaves the result exact.
std::vector<MatchBlock> myersOfRange(const LineNumbers &lines, const Range &range, const CompareControl &control)
{
    std::unordered_map<int, int> sides;
    for (int i = range.left0; i < range.left1; ++i)
        sides[lines.left[i]] |= 1;
    for (int i = range.right0; i < range.right1; ++i)
        sides[lines.right[i]] |= 2;
    std::vector<int> leftIds, rightIds, leftLines, rightLines;
    for (int i = range.left0; i < range.left1; ++i) {
        if (sides[lines.left[i]] == 3) {
            leftIds.push_back(lines.left[i]);
            leftLines.push_back(i);
        }
    }
    for (int i = range.right0; i < range.right1; ++i) {
        if (sides[lines.right[i]] == 3) {
            rightIds.push_back(lines.right[i]);
            rightLines.push_back(i);
        }
    }
    const int depth = std::max(2048, int(2 * std::sqrt(double(leftIds.size() + rightIds.size()))));
    std::vector<MatchBlock> result;
    for (const MatchBlock &block : myersMatches(leftIds, rightIds, depth, control)) {
        for (qint64 i = 0; i < block.length; ++i) {
            const int line = leftLines[size_t(block.left + i)];
            result.push_back({line, rightLines[size_t(block.right + i)], 1, lines.leftWeights[line]});
        }
    }
    return result;
}

// The heaviest common subsequence of a small range, by its full table.
std::vector<MatchBlock> heaviestOfSmallRange(const LineNumbers &lines, const Range &range)
{
    const int n = range.left1 - range.left0;
    const int m = range.right1 - range.right0;
    std::vector<int> best(size_t(n + 1) * size_t(m + 1), 0);
    const auto at = [&](int i, int j) -> int & { return best[size_t(i) * size_t(m + 1) + size_t(j)]; };
    for (int i = n - 1; i >= 0; --i) {
        for (int j = m - 1; j >= 0; --j) {
            at(i, j) = std::max(at(i + 1, j), at(i, j + 1));
            if (lines.left[range.left0 + i] == lines.right[range.right0 + j])
                at(i, j) = std::max(at(i, j), at(i + 1, j + 1) + lines.leftWeights[range.left0 + i]);
        }
    }
    std::vector<MatchBlock> result;
    for (int i = 0, j = 0; i < n && j < m;) {
        const int weight = lines.leftWeights[range.left0 + i];
        if (lines.left[range.left0 + i] == lines.right[range.right0 + j] && at(i, j) == at(i + 1, j + 1) + weight) {
            result.push_back({range.left0 + i, range.right0 + j, 1, weight});
            ++i;
            ++j;
        } else if (at(i, j) == at(i + 1, j)) {
            ++i;
        } else {
            ++j;
        }
    }
    return result;
}

quint64 sectionHash(std::span<const int> ids, int from, int size)
{
    quint64 value = 1469598103934665603ULL;
    for (int i = 0; i < size; ++i)
        value = (value ^ quint64(quint32(ids[size_t(from + i)]))) * 1099511628211ULL * 31 + (value >> 29);
    return value;
}

// The sections of `size` lines that occur exactly once on each side, joined
// where they continue each other.
std::vector<MatchBlock> uniqueSections(const LineNumbers &lines, const Range &range, int size)
{
    struct Seen
    {
        int leftCount = 0;
        int rightCount = 0;
        int rightLine = 0;
    };
    if (range.left1 - range.left0 < size || range.right1 - range.right0 < size)
        return {};
    std::unordered_map<quint64, Seen> seen;
    seen.reserve(size_t(range.left1 - range.left0));
    std::vector<quint64> leftHashes;
    for (int i = range.left0; i + size <= range.left1; ++i) {
        leftHashes.push_back(sectionHash(lines.left, i, size));
        ++seen[leftHashes.back()].leftCount;
    }
    for (int i = range.right0; i + size <= range.right1; ++i) {
        const auto found = seen.find(sectionHash(lines.right, i, size));
        if (found != seen.end()) {
            ++found->second.rightCount;
            found->second.rightLine = i;
        }
    }
    std::vector<MatchBlock> blocks;
    for (int i = range.left0; i + size <= range.left1; ++i) {
        const Seen &entry = seen[leftHashes[size_t(i - range.left0)]];
        if (entry.leftCount != 1 || entry.rightCount != 1)
            continue;
        const int j = entry.rightLine;
        if (!std::ranges::equal(lines.left.subspan(size_t(i), size_t(size)), lines.right.subspan(size_t(j), size_t(size))))
            continue;
        if (!blocks.empty()) {
            MatchBlock &last = blocks.back();
            if (last.left + last.length - size + 1 == i && last.right - last.left == j - i) {
                ++last.length;
                last.weight += lines.leftWeights[size_t(i + size - 1)];
                continue;
            }
        }
        MatchBlock block{i, j, size, 0};
        for (int k = 0; k < size; ++k)
            block.weight += lines.leftWeights[size_t(i + k)];
        blocks.push_back(block);
    }
    return blocks;
}

// Matches the section sizes in turn, each inside the gaps the larger left.
std::vector<MatchBlock> matchBySections(const LineNumbers &lines, const std::vector<int> &sizes,
                                        bool weighSmallGaps, const CompareControl &control)
{
    struct Task
    {
        Range range;
        size_t level;
    };
    std::vector<MatchBlock> result;
    std::vector<Task> stack{{{0, int(lines.left.size()), 0, int(lines.right.size())}, 0}};
    while (!stack.empty()) {
        auto [range, level] = stack.back();
        stack.pop_back();
        const qint64 total = std::max<qint64>(1, qint64(lines.left.size()));
        reportProgress(control, int(30 + 40 * (total - range.left1) / total));
        while (range.left0 < range.left1 && range.right0 < range.right1
               && lines.left[size_t(range.left0)] == lines.right[size_t(range.right0)]) {
            result.push_back({range.left0, range.right0, 1, 1});
            ++range.left0;
            ++range.right0;
        }
        while (range.left0 < range.left1 && range.right0 < range.right1
               && lines.left[size_t(range.left1 - 1)] == lines.right[size_t(range.right1 - 1)]) {
            --range.left1;
            --range.right1;
            result.push_back({range.left1, range.right1, 1, 1});
        }
        if (range.left0 == range.left1 || range.right0 == range.right1)
            continue;
        if (level == sizes.size()) {
            const qint64 cells = qint64(range.left1 - range.left0) * (range.right1 - range.right0);
            const auto rest = weighSmallGaps && cells <= smallRangeCells ? heaviestOfSmallRange(lines, range)
                                                                         : myersOfRange(lines, range, control);
            result.insert(result.end(), rest.begin(), rest.end());
            continue;
        }
        const auto chain = heaviestChain(uniqueSections(lines, range, sizes[level]));
        // In a smaller gap a line may have become unique, so the last size is
        // repeated until it finds nothing any more.
        const size_t next = !chain.empty() && level + 1 == sizes.size() ? level : level + 1;
        Range gap = range;
        for (const MatchBlock &block : chain) {
            for (qint64 i = 0; i < block.length; ++i)
                result.push_back({block.left + i, block.right + i, 1, 1});
            gap.left1 = int(block.left);
            gap.right1 = int(block.right);
            stack.push_back({gap, next});
            gap.left0 = int(block.left + block.length);
            gap.right0 = int(block.right + block.length);
        }
        gap.left1 = range.left1;
        gap.right1 = range.right1;
        stack.push_back({gap, next});
    }
    std::ranges::sort(result, {}, &MatchBlock::left);
    return result;
}

} // namespace

std::vector<MatchBlock> matchStandard(const LineNumbers &lines, int skewTolerance, const CompareControl &control)
{
    std::vector<MatchBlock> matches = matchBySections(lines, {32, 8, 2, 1}, true, control);
    // A match counts when it is within the tolerance of the match before it or
    // of the end, where the two sides come together again.
    const qint64 endOffset = qint64(lines.right.size()) - qint64(lines.left.size());
    qint64 offset = 0;
    std::erase_if(matches, [&](const MatchBlock &match) {
        const qint64 own = match.right - match.left;
        if (std::abs(own - offset) > skewTolerance && std::abs(own - endOffset) > skewTolerance)
            return true;
        offset = own;
        return false;
    });
    return matches;
}

std::vector<MatchBlock> matchMyers(const LineNumbers &lines, const CompareControl &control)
{
    return myersOfRange(lines, {0, int(lines.left.size()), 0, int(lines.right.size())}, control);
}

std::vector<MatchBlock> matchPatience(const LineNumbers &lines, const CompareControl &control)
{
    return matchBySections(lines, {1}, false, control);
}

void placeGaps(std::vector<MatchBlock> &matches, const LineNumbers &lines,
               const std::function<int(bool onLeft, qint64 first, qint64 last)> &score)
{
    const qint64 count = qint64(matches.size());
    // The match before the first and after the last are the ends.
    const auto leftOf = [&](qint64 index) {
        return index < 0 ? -1 : index < count ? matches[size_t(index)].left : qint64(lines.left.size());
    };
    const auto rightOf = [&](qint64 index) {
        return index < 0 ? -1 : index < count ? matches[size_t(index)].right : qint64(lines.right.size());
    };
    const auto adjoin = [&](qint64 index) {
        return leftOf(index) == leftOf(index - 1) + 1 && rightOf(index) == rightOf(index - 1) + 1;
    };
    for (qint64 next = 0; next <= count; ++next) {
        const qint64 leftGap = leftOf(next) - leftOf(next - 1) - 1;
        const qint64 rightGap = rightOf(next) - rightOf(next - 1) - 1;
        if ((leftGap > 0) == (rightGap > 0))
            continue;
        const bool onLeft = leftGap > 0;
        const std::span<const int> side = onLeft ? lines.left : lines.right;
        const qint64 length = onLeft ? leftGap : rightGap;
        const qint64 first = (onLeft ? leftOf(next - 1) : rightOf(next - 1)) + 1;
        // The gap may pass a match when the match behind that adjoins it.
        qint64 up = 0;
        while (next - 1 - up >= 0 && adjoin(next - 1 - up)
               && side[size_t(first - up - 1)] == side[size_t(first + length - up - 1)])
            ++up;
        qint64 down = 0;
        while (next + down < count && adjoin(next + down + 1)
               && side[size_t(first + down)] == side[size_t(first + length + down)])
            ++down;
        qint64 best = 0;
        int bestScore = 0;
        for (qint64 move = -up; move <= down; ++move) {
            const int found = score(onLeft, first + move, first + move + length);
            if (move == -up || found >= bestScore) {
                best = move;
                bestScore = found;
            }
        }
        const auto shift = [&](qint64 index, qint64 by) {
            (onLeft ? matches[size_t(index)].left : matches[size_t(index)].right) += by;
        };
        for (qint64 i = 0; i < -best; ++i)
            shift(next - 1 - i, length);
        for (qint64 i = 0; i < best; ++i)
            shift(next + i, -length);
        if (best > 0)
            next += best;
    }
}

} // namespace chrono_compare
