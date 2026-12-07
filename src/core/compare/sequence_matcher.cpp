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

#include "sequence_matcher.h"

#include <algorithm>
#include <numeric>

// --- Version ------------------------------------------------------------
// sequence_matcher.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

struct Box
{
    int left0, left1, right0, right1;
};

struct Snake
{
    int left0, right0, left1, right1;
};

class MyersMatcher
{
public:
    MyersMatcher(std::span<const int> left, std::span<const int> right, int maximumDepth,
                 const CompareControl &control)
        : m_left(left), m_right(right), m_maximumDepth(std::max(maximumDepth, 1)), m_control(control)
    {
        const size_t size = std::min(left.size() + right.size(), size_t(m_maximumDepth) + 2) + 4;
        m_forward.resize(2 * size);
        m_backward.resize(2 * size);
        m_middle = int(size);
    }

    std::vector<MatchBlock> run()
    {
        std::vector<Box> stack{{0, int(m_left.size()), 0, int(m_right.size())}};
        while (!stack.empty()) {
            Box box = stack.back();
            stack.pop_back();
            stopIfCancelled(m_control);
            int prefix = 0;
            while (box.left0 + prefix < box.left1 && box.right0 + prefix < box.right1
                   && m_left[box.left0 + prefix] == m_right[box.right0 + prefix])
                ++prefix;
            add(box.left0, box.right0, prefix);
            box.left0 += prefix;
            box.right0 += prefix;
            int suffix = 0;
            while (box.left0 < box.left1 - suffix && box.right0 < box.right1 - suffix
                   && m_left[box.left1 - 1 - suffix] == m_right[box.right1 - 1 - suffix])
                ++suffix;
            add(box.left1 - suffix, box.right1 - suffix, suffix);
            box.left1 -= suffix;
            box.right1 -= suffix;
            if (box.left0 == box.left1 || box.right0 == box.right1)
                continue;
            const Snake snake = middleSnake(box);
            add(box.left0 + snake.left0, box.right0 + snake.right0, snake.left1 - snake.left0);
            stack.push_back({box.left0, box.left0 + snake.left0, box.right0, box.right0 + snake.right0});
            stack.push_back({box.left0 + snake.left1, box.left1, box.right0 + snake.right1, box.right1});
        }
        std::ranges::sort(m_blocks, {}, &MatchBlock::left);
        return std::move(m_blocks);
    }

private:
    void add(int left, int right, int length)
    {
        if (length > 0)
            m_blocks.push_back({left, right, length, length});
    }

    Snake middleSnake(const Box &box)
    {
        const int n = box.left1 - box.left0;
        const int m = box.right1 - box.right0;
        const int *a = m_left.data() + box.left0;
        const int *b = m_right.data() + box.right0;
        const int delta = n - m;
        const bool odd = delta & 1;
        int *forward = m_forward.data() + m_middle;
        int *backward = m_backward.data() + m_middle;
        forward[1] = backward[1] = 0;
        for (int d = 0;; ++d) {
            if ((d & 63) == 63)
                stopIfCancelled(m_control);
            const int low = -(d - 2 * std::max(0, d - m));
            const int high = d - 2 * std::max(0, d - n);
            for (int k = low; k <= high; k += 2) {
                int x = (k == -d || (k != d && forward[k - 1] < forward[k + 1])) ? forward[k + 1]
                                                                                 : forward[k - 1] + 1;
                int y = x - k;
                const int x0 = x;
                const int y0 = y;
                while (x < n && y < m && a[x] == b[y]) {
                    ++x;
                    ++y;
                }
                forward[k] = x;
                // A path that ran off an edge meets nothing any more.
                if (x > n || y > m)
                    continue;
                const int other = delta - k;
                if (odd && other >= -(d - 1) && other <= d - 1 && x + backward[other] >= n
                    && backward[other] <= n && backward[other] - other <= m)
                    return {x0, y0, x, y};
            }
            for (int k = low; k <= high; k += 2) {
                int x = (k == -d || (k != d && backward[k - 1] < backward[k + 1])) ? backward[k + 1]
                                                                                   : backward[k - 1] + 1;
                int y = x - k;
                const int x0 = x;
                const int y0 = y;
                while (x < n && y < m && a[n - 1 - x] == b[m - 1 - y]) {
                    ++x;
                    ++y;
                }
                backward[k] = x;
                if (x > n || y > m)
                    continue;
                const int other = delta - k;
                if (!odd && other >= -d && other <= d && x + forward[other] >= n && forward[other] <= n
                    && forward[other] - other <= m)
                    return {n - x, m - y, n - x0, m - y0};
            }
            if (d >= m_maximumDepth) {
                int bestX = 0;
                int bestY = 0;
                for (int k = low; k <= high; k += 2) {
                    const int x = forward[k];
                    const int y = x - k;
                    if (x <= n && y <= m && x + y > bestX + bestY) {
                        bestX = x;
                        bestY = y;
                    }
                }
                return {bestX, bestY, bestX, bestY};
            }
        }
    }

    std::span<const int> m_left;
    std::span<const int> m_right;
    int m_maximumDepth;
    const CompareControl &m_control;
    std::vector<int> m_forward;
    std::vector<int> m_backward;
    int m_middle = 0;
    std::vector<MatchBlock> m_blocks;
};

} // namespace

std::vector<MatchBlock> myersMatches(std::span<const int> left, std::span<const int> right, int maximumDepth,
                                     const CompareControl &control)
{
    return MyersMatcher(left, right, maximumDepth, control).run();
}

std::vector<MatchBlock> heaviestChain(std::vector<MatchBlock> blocks)
{
    const size_t count = blocks.size();
    if (count < 2)
        return blocks;
    std::ranges::sort(blocks, {}, &MatchBlock::left);
    std::vector<qint64> rightEnds;
    rightEnds.reserve(count);
    for (const MatchBlock &block : blocks)
        rightEnds.push_back(block.right + block.length);
    std::ranges::sort(rightEnds);

    // For every block the heaviest chain before it: the blocks that ended on
    // the left are held in a tree of maxima over where they ended on the right.
    std::vector<int> tree(count + 1, -1);
    std::vector<qint64> total(count);
    std::vector<int> previous(count, -1);
    std::vector<int> byEnd(count);
    std::iota(byEnd.begin(), byEnd.end(), 0);
    std::ranges::sort(byEnd, {}, [&](int i) { return blocks[size_t(i)].left + blocks[size_t(i)].length; });
    size_t ended = 0;
    int best = -1;
    for (size_t i = 0; i < count; ++i) {
        for (; ended < count; ++ended) {
            const int index = byEnd[ended];
            const MatchBlock &block = blocks[size_t(index)];
            if (block.left + block.length > blocks[i].left)
                break;
            const auto rank = std::ranges::lower_bound(rightEnds, block.right + block.length) - rightEnds.begin();
            for (size_t node = size_t(rank) + 1; node <= count; node += node & (~node + 1)) {
                if (tree[node] < 0 || total[size_t(tree[node])] < total[size_t(index)])
                    tree[node] = index;
            }
        }
        int before = -1;
        const auto rank = std::ranges::upper_bound(rightEnds, blocks[i].right) - rightEnds.begin();
        for (size_t node = size_t(rank); node > 0; node -= node & (~node + 1)) {
            if (tree[node] >= 0 && (before < 0 || total[size_t(tree[node])] > total[size_t(before)]))
                before = tree[node];
        }
        previous[i] = before;
        total[i] = blocks[i].weight + (before < 0 ? 0 : total[size_t(before)]);
        if (best < 0 || total[i] > total[size_t(best)])
            best = int(i);
    }
    std::vector<MatchBlock> chain;
    for (int i = best; i >= 0; i = previous[size_t(i)])
        chain.push_back(blocks[size_t(i)]);
    std::ranges::reverse(chain);
    return chain;
}

} // namespace chrono_compare
