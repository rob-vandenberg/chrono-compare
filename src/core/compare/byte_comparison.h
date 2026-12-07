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

#include "compare_control.h"

#include <QtGlobal>

#include <vector>

// --- Version ------------------------------------------------------------
// byte_comparison.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

// The bytes of one side, read in blocks from any place, in any order.
class ByteSource
{
public:
    virtual ~ByteSource() = default;
    virtual qint64 size() const = 0;
    // Reads exactly `length` bytes into `buffer`; false when that fails.
    virtual bool read(qint64 offset, char *buffer, qint64 length) = 0;
};

enum class ByteAlignment {
    None,     // byte by byte at the same place
    Fast,     // large equal blocks are found where insertions moved them
    Complete, // the parts between those blocks are aligned as well
};

enum class ByteRangeKind { Same, Different, LeftOnly, RightOnly };

struct ByteRange
{
    qint64 leftStart = 0;
    qint64 leftLength = 0;
    qint64 rightStart = 0;
    qint64 rightLength = 0;
    ByteRangeKind kind = ByteRangeKind::Same;

    bool operator==(const ByteRange &) const = default;
};

enum class ByteComparisonOutcome { Finished, Cancelled, ReadError };

struct ByteComparison
{
    ByteComparisonOutcome outcome = ByteComparisonOutcome::Finished;
    // Every byte of both sides is in exactly one range, in ascending order.
    // Same and Different ranges are equally long on both sides.
    std::vector<ByteRange> ranges;
    // False when there were so many ranges that short equal parts were counted
    // into the differences around them.
    bool exact = true;
};

ByteComparison compareBytes(ByteSource &left, ByteSource &right, ByteAlignment alignment,
                            const CompareControl &control = {});

} // namespace chrono_compare
