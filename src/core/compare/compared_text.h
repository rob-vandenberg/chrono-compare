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

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>

// --- Version ------------------------------------------------------------
// compared_text.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

enum class CompareSide { Left, Right };

enum class ComparedLineEnding { None, Lf, CrLf, Cr };

// A part of a line that belongs to a grammar element (a comment, a string).
struct ElementRange
{
    int start = 0;
    int length = 0;
    int element = 0;
};

// One side of a comparison. Everything except the lines may be left empty.
// The strings are implicitly shared: a copy is cheap.
struct ComparedText
{
    QStringList lines;
    QList<ComparedLineEnding> endings;                     // per line; missing means Lf
    QList<int> weights;                                    // per line; missing means 0
    std::function<QList<ElementRange>(int line)> elements; // sorted, not overlapping
    QSet<int> ignoredLines;                                // the person suppressed their differences

    int count() const { return int(lines.size()); }
    ComparedLineEnding ending(int line) const
    {
        return line < endings.size() ? endings.at(line) : ComparedLineEnding::Lf;
    }
    int weight(int line) const { return line < weights.size() ? weights.at(line) : 0; }
    QList<ElementRange> elementRanges(int line) const
    {
        return elements ? elements(line) : QList<ElementRange>();
    }
};

} // namespace chrono_compare
