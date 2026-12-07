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

#include "byte_comparison.h"

#include "sequence_matcher.h"

#include <algorithm>
#include <unordered_map>

// --- Version ------------------------------------------------------------
// byte_comparison.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 windowSize = 1024 * 1024;
constexpr qint64 jumpWindowSize = 16 * 1024;
constexpr qint64 chunkSize = 64 * 1024;
constexpr size_t maximumRanges = 1000000;
// Anchor blocks: at least this large at first, and at most so many of them.
constexpr qint64 firstBlockSize = 64;
constexpr qint64 smallestBlockSize = 8;
constexpr qint64 maximumBlocks = 200000;
// Up to here a stretch is aligned byte by byte.
constexpr qint64 smallStretch = 16 * 1024;
constexpr int maximumByteDepth = 1024;
// A shorter run of equal bytes between insertions is a coincidence.
constexpr qint64 shortestRun = 4;

struct ReadFailure
{
};

// Reads through a window, so that both walking and jumping stay cheap.
class WindowReader
{
public:
    explicit WindowReader(ByteSource &source) : m_source(source), m_size(std::max<qint64>(0, source.size())) {}

    qint64 size() const { return m_size; }

    quint8 at(qint64 offset)
    {
        if (offset < m_start || offset >= m_start + qint64(m_window.size()))
            load(offset, 1);
        return quint8(m_window[size_t(offset - m_start)]);
    }

    const char *view(qint64 offset, qint64 length)
    {
        if (offset < m_start || offset + length > m_start + qint64(m_window.size()))
            load(offset, length);
        return m_window.data() + (offset - m_start);
    }

private:
    // Reads much ahead while walking and little after a jump.
    void load(qint64 offset, qint64 length)
    {
        const qint64 end = m_start + qint64(m_window.size());
        const bool forward = offset >= m_start && offset <= end;
        const bool backward = offset == m_start - 1;
        m_length = forward || backward ? std::min(windowSize, m_length * 4) : jumpWindowSize;
        m_length = std::max(m_length, length);
        const qint64 start = std::max<qint64>(0, backward ? offset - m_length * 3 / 4 : offset);
        std::vector<char> window(size_t(std::min(m_length, m_size - start)));
        if (window.empty() || !m_source.read(start, window.data(), qint64(window.size())))
            throw ReadFailure();
        m_window = std::move(window);
        m_start = start;
    }

    ByteSource &m_source;
    qint64 m_size;
    qint64 m_start = 0;
    qint64 m_length = jumpWindowSize;
    std::vector<char> m_window;
};

struct Stretch
{
    qint64 left0, left1, right0, right1;
};

class ByteComparer
{
public:
    ByteComparer(ByteSource &left, ByteSource &right, const CompareControl &control, ByteComparison &result)
        : m_left(left), m_right(right), m_control(control), m_result(result)
    {
    }

    void run(ByteAlignment alignment)
    {
        const Stretch all{0, m_left.size(), 0, m_right.size()};
        if (alignment == ByteAlignment::None) {
            pairInPlace(all);
        } else {
            m_complete = alignment == ByteAlignment::Complete;
            align(all, std::max(firstBlockSize, std::max(m_left.size(), m_right.size()) / maximumBlocks));
        }
        if (m_shortestSame > 1)
            foldShortRanges();
        reportProgress(m_control, 100);
    }

private:
    void tick(qint64 bytes)
    {
        m_sinceTick += bytes;
        if (m_sinceTick < chunkSize)
            return;
        m_sinceTick = 0;
        const qint64 total = std::max<qint64>(1, m_left.size() + m_right.size());
        const ByteRange last = m_result.ranges.empty() ? ByteRange() : m_result.ranges.back();
        const qint64 done = last.leftStart + last.leftLength + last.rightStart + last.rightLength;
        reportProgress(m_control, int(std::min<qint64>(99, done * 100 / total)));
    }

    void add(qint64 left, qint64 leftLength, qint64 right, qint64 rightLength, ByteRangeKind kind)
    {
        if (leftLength + rightLength == 0)
            return;
        std::vector<ByteRange> &ranges = m_result.ranges;
        if (!ranges.empty() && ranges.back().kind == kind) {
            ranges.back().leftLength += leftLength;
            ranges.back().rightLength += rightLength;
            return;
        }
        ranges.push_back({left, leftLength, right, rightLength, kind});
        // Random bytes would fill the memory with ranges.
        if (ranges.size() > m_rangeLimit) {
            m_shortestSame = std::min<qint64>(m_shortestSame * 16, chunkSize);
            foldShortRanges();
            m_rangeLimit = std::max(maximumRanges, 2 * ranges.size());
        }
    }

    // Counts short equal parts into the differences around them.
    void foldShortRanges()
    {
        std::vector<ByteRange> folded;
        const std::vector<ByteRange> &ranges = m_result.ranges;
        for (size_t i = 0; i < ranges.size(); ++i) {
            ByteRange range = ranges[i];
            if (range.kind == ByteRangeKind::Same && range.leftLength < m_shortestSame && i > 0
                && i + 1 < ranges.size()) {
                range.kind = ByteRangeKind::Different;
                m_result.exact = false;
            }
            if (!folded.empty() && folded.back().kind == range.kind) {
                folded.back().leftLength += range.leftLength;
                folded.back().rightLength += range.rightLength;
            } else {
                folded.push_back(range);
            }
        }
        m_result.ranges = std::move(folded);
    }

    qint64 commonPrefix(const Stretch &part)
    {
        const qint64 limit = std::min(part.left1 - part.left0, part.right1 - part.right0);
        qint64 length = 0;
        while (length < limit) {
            const qint64 chunk = std::min(chunkSize, limit - length);
            const char *l = m_left.view(part.left0 + length, chunk);
            const char *r = m_right.view(part.right0 + length, chunk);
            const qint64 same = std::mismatch(l, l + chunk, r).first - l;
            length += same;
            tick(same);
            if (same < chunk)
                break;
        }
        return length;
    }

    qint64 commonSuffix(const Stretch &part)
    {
        const qint64 limit = std::min(part.left1 - part.left0, part.right1 - part.right0);
        qint64 length = 0;
        while (length < limit && m_left.at(part.left1 - 1 - length) == m_right.at(part.right1 - 1 - length)) {
            ++length;
            tick(1);
        }
        return length;
    }

    // Byte by byte at the same place; what is longer is on one side only.
    void pairInPlace(const Stretch &part)
    {
        const qint64 common = std::min(part.left1 - part.left0, part.right1 - part.right0);
        for (qint64 done = 0; done < common;) {
            const qint64 chunk = std::min(chunkSize, common - done);
            const char *l = m_left.view(part.left0 + done, chunk);
            const char *r = m_right.view(part.right0 + done, chunk);
            for (qint64 i = 0; i < chunk;) {
                const bool same = l[i] == r[i];
                qint64 end = i + 1;
                while (end < chunk && (l[end] == r[end]) == same)
                    ++end;
                add(part.left0 + done + i, end - i, part.right0 + done + i, end - i,
                    same ? ByteRangeKind::Same : ByteRangeKind::Different);
                i = end;
            }
            done += chunk;
            tick(chunk);
        }
        add(part.left0 + common, part.left1 - part.left0 - common, part.right0 + common, 0,
            ByteRangeKind::LeftOnly);
        add(part.left1, 0, part.right0 + common, part.right1 - part.right0 - common, ByteRangeKind::RightOnly);
    }

    void align(Stretch part, qint64 blockSize)
    {
        const qint64 prefix = commonPrefix(part);
        add(part.left0, prefix, part.right0, prefix, ByteRangeKind::Same);
        part.left0 += prefix;
        part.right0 += prefix;
        const qint64 suffix = commonSuffix(part);
        part.left1 -= suffix;
        part.right1 -= suffix;
        alignMiddle(part, blockSize);
        add(part.left1, suffix, part.right1, suffix, ByteRangeKind::Same);
    }

    void alignMiddle(const Stretch &part, qint64 blockSize)
    {
        const qint64 leftLength = part.left1 - part.left0;
        const qint64 rightLength = part.right1 - part.right0;
        if (leftLength == 0 || rightLength == 0) {
            pairInPlace(part);
        } else if (m_complete && leftLength <= smallStretch && rightLength <= smallStretch) {
            alignSmall(part);
        } else if (blockSize < smallestBlockSize || leftLength / blockSize > 2 * maximumBlocks) {
            pairInPlace(part);
        } else if (leftLength < blockSize || rightLength < blockSize) {
            if (m_complete)
                alignMiddle(part, blockSize / 4);
            else
                pairInPlace(part);
        } else {
            alignByBlocks(part, blockSize);
        }
    }

    void alignByBlocks(const Stretch &part, qint64 blockSize)
    {
        const std::vector<MatchBlock> chain = heaviestChain(equalBlocks(part, blockSize));
        Stretch gap = part;
        const auto alignGap = [&] {
            // The edges of a block are not where the equal bytes end.
            align(gap, m_complete ? blockSize / 4 : 0);
        };
        for (const MatchBlock &block : chain) {
            gap.left1 = block.left;
            gap.right1 = block.right;
            alignGap();
            add(block.left, block.length, block.right, block.length, ByteRangeKind::Same);
            gap.left0 = block.left + block.length;
            gap.right0 = block.right + block.length;
        }
        gap.left1 = part.left1;
        gap.right1 = part.right1;
        alignGap();
    }

    // Blocks of the left, at multiples of the block size, that are found
    // anywhere on the right; each as far as the equal bytes go on.
    std::vector<MatchBlock> equalBlocks(const Stretch &part, qint64 blockSize)
    {
        constexpr quint64 factor = 0x9E3779B97F4A7C15ULL | 1;
        quint64 leaving = 1;
        for (qint64 i = 1; i < blockSize; ++i)
            leaving *= factor;
        std::unordered_map<quint64, qint64> places; // -1: occurs more than once
        for (qint64 start = part.left0; start + blockSize <= part.left1; start += blockSize) {
            quint64 hash = 0;
            for (qint64 i = 0; i < blockSize; ++i)
                hash = hash * factor + m_left.at(start + i) + 1;
            const auto [place, isNew] = places.try_emplace(hash, start);
            if (!isNew)
                place->second = -1;
            tick(blockSize);
        }
        std::vector<MatchBlock> blocks;
        qint64 start = part.right0;
        bool hashed = false;
        quint64 hash = 0;
        std::vector<quint8> bytes(size_t(blockSize), 0); // of the block at `start`, as a ring
        while (start + blockSize <= part.right1) {
            if (!hashed) {
                hash = 0;
                for (qint64 i = start; i < start + blockSize; ++i) {
                    bytes[size_t(i % blockSize)] = m_right.at(i);
                    hash = hash * factor + bytes[size_t(i % blockSize)] + 1;
                }
                hashed = true;
            }
            tick(1);
            const auto found = places.find(hash);
            if (found != places.end() && found->second >= 0) {
                const qint64 length = commonPrefix({found->second, part.left1, start, part.right1});
                if (length >= blockSize) {
                    blocks.push_back({found->second, start, length, length});
                    start += length;
                    hashed = false;
                    continue;
                }
            }
            if (start + blockSize < part.right1) {
                quint8 &byte = bytes[size_t(start % blockSize)];
                hash = (hash - (byte + quint64(1)) * leaving) * factor;
                byte = m_right.at(start + blockSize);
                hash += byte + quint64(1);
            }
            ++start;
        }
        return blocks;
    }

    void alignSmall(const Stretch &part)
    {
        const qint64 leftLength = part.left1 - part.left0;
        const qint64 rightLength = part.right1 - part.right0;
        // Equally long parts were changed in place.
        if (leftLength == rightLength) {
            pairInPlace(part);
            return;
        }
        std::vector<int> left, right;
        for (qint64 i = part.left0; i < part.left1; ++i)
            left.push_back(m_left.at(i));
        for (qint64 i = part.right0; i < part.right1; ++i)
            right.push_back(m_right.at(i));
        tick(leftLength + rightLength);
        Stretch gap = part;
        for (const MatchBlock &block : myersMatches(left, right, maximumByteDepth, m_control)) {
            if (block.length < shortestRun)
                continue;
            gap.left1 = part.left0 + block.left;
            gap.right1 = part.right0 + block.right;
            pairInPlace(gap);
            add(gap.left1, block.length, gap.right1, block.length, ByteRangeKind::Same);
            gap.left0 = gap.left1 + block.length;
            gap.right0 = gap.right1 + block.length;
        }
        gap.left1 = part.left1;
        gap.right1 = part.right1;
        pairInPlace(gap);
    }

    WindowReader m_left;
    WindowReader m_right;
    const CompareControl &m_control;
    ByteComparison &m_result;
    bool m_complete = false;
    qint64 m_shortestSame = 1;
    size_t m_rangeLimit = maximumRanges;
    qint64 m_sinceTick = 0;
};

} // namespace

ByteComparison compareBytes(ByteSource &left, ByteSource &right, ByteAlignment alignment,
                            const CompareControl &control)
{
    ByteComparison result;
    try {
        ByteComparer(left, right, control, result).run(alignment);
    } catch (const CompareCancelled &) {
        result = {ByteComparisonOutcome::Cancelled, {}, true};
    } catch (const ReadFailure &) {
        result = {ByteComparisonOutcome::ReadError, {}, true};
    }
    return result;
}

} // namespace chrono_compare
