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

#include "line_similarity.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// line_similarity.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

namespace {

constexpr int minimumSimilarity = 500; // of 1000
constexpr int comparedCharacters = 200;

using Signature = std::vector<quint32>;

// The pairs of neighboring characters of a line, sorted.
Signature signatureOf(const QString &line)
{
    const QStringView text = QStringView(line).trimmed().left(comparedCharacters);
    Signature signature;
    if (text.size() == 1)
        signature.push_back(text.at(0).unicode());
    for (qsizetype i = 0; i + 1 < text.size(); ++i)
        signature.push_back((quint32(text.at(i).unicode()) << 16) | text.at(i + 1).unicode());
    std::ranges::sort(signature);
    return signature;
}

int similarity(const Signature &left, const Signature &right)
{
    const size_t total = left.size() + right.size();
    if (total == 0)
        return 1000;
    // Not even a full match of the shorter line would be enough.
    if (2000 * std::min(left.size(), right.size()) / total < size_t(minimumSimilarity))
        return 0;
    size_t common = 0;
    for (auto l = left.begin(), r = right.begin(); l != left.end() && r != right.end();) {
        if (*l == *r) {
            ++common;
            ++l;
            ++r;
        } else if (*l < *r) {
            ++l;
        } else {
            ++r;
        }
    }
    return int(2000 * common / total);
}

} // namespace

std::vector<MatchBlock> matchSimilarLines(const std::vector<QString> &left, const std::vector<QString> &right,
                                          int skewTolerance, qint64 &budget, const CompareControl &control)
{
    const qint64 n = qint64(left.size());
    const qint64 m = qint64(right.size());
    if (n == 0 || m == 0)
        return {};
    const qint64 width = std::min<qint64>(m, budget / n);
    if (width < 1)
        return {};
    budget -= n * width;
    std::vector<Signature> leftSignatures, rightSignatures;
    for (const QString &line : left)
        leftSignatures.push_back(signatureOf(line));
    for (const QString &line : right)
        rightSignatures.push_back(signatureOf(line));

    // Each row of the table covers `width` right lines around the diagonal;
    // the row below starts at the same column or further right.
    enum Step : char { Down, Across, Pair };
    const auto firstOf = [&](qint64 i) {
        return i >= n ? m - width : std::clamp<qint64>(i * m / n - width / 2, 0, m - width);
    };
    std::vector<char> steps(size_t(n * width));
    std::vector<int> below(size_t(width + 1), 0);
    std::vector<int> current(size_t(width + 1), 0);
    for (qint64 i = n - 1; i >= 0; --i) {
        stopIfCancelled(control);
        const qint64 first = firstOf(i);
        const qint64 firstBelow = firstOf(i + 1);
        // Left of the band below, one can only go on to where it starts.
        const auto belowAt = [&](qint64 j) { return below[size_t(std::clamp<qint64>(j - firstBelow, 0, width))]; };
        current[size_t(width)] = belowAt(first + width);
        for (qint64 j = first + width - 1; j >= first; --j) {
            int best = belowAt(j);
            char step = Down;
            if (current[size_t(j - first + 1)] > best) {
                best = current[size_t(j - first + 1)];
                step = Across;
            }
            const qint64 offset = j - i;
            const bool near = std::abs(offset) <= skewTolerance || std::abs(offset - (m - n)) <= skewTolerance;
            const int alike = !near ? 0 : similarity(leftSignatures[size_t(i)], rightSignatures[size_t(j)]);
            if (alike >= minimumSimilarity && alike + belowAt(j + 1) >= best) {
                best = alike + belowAt(j + 1);
                step = Pair;
            }
            current[size_t(j - first)] = best;
            steps[size_t(i * width + j - first)] = step;
        }
        std::swap(below, current);
    }
    std::vector<MatchBlock> result;
    for (qint64 i = 0, j = 0; i < n && j < m;) {
        const qint64 first = firstOf(i);
        j = std::max(j, first);
        if (j >= first + width) {
            ++i;
            continue;
        }
        switch (steps[size_t(i * width + j - first)]) {
        case Pair:
            result.push_back({i, j, 1, 1});
            ++i;
            ++j;
            break;
        case Across:
            ++j;
            break;
        default:
            ++i;
        }
    }
    return result;
}

} // namespace chrono_compare
