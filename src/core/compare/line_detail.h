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

#include "line_classifier.h"

// --- Version ------------------------------------------------------------
// line_detail.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: A type named apart from the one of the grammars
// v0.0.4: Initial release

namespace chrono_compare {

enum class DifferenceKind { Same, Unimportant, Important };

// A difference within a pair of lines; either side may be empty.
struct LineDifference
{
    int leftStart = 0;
    int leftLength = 0;
    int rightStart = 0;
    int rightLength = 0;
    DifferenceKind kind = DifferenceKind::Important;
    bool replacement = false; // made unimportant by a text replacement

    bool operator==(const LineDifference &) const = default;
};

// A line with its grammar elements.
struct ComparedLine
{
    QString text;
    QList<ElementRange> elements;
};

// How two lines compare as a whole, without their endings.
struct LineVerdict
{
    DifferenceKind kind = DifferenceKind::Same;
    bool replacement = false;
};
LineVerdict compareLines(const LineClassifier &classifier, const ComparedLine &left, const ComparedLine &right);

// The differences within two lines, from left to right.
QList<LineDifference> lineDifferences(const LineClassifier &classifier, const ComparedLine &left,
                                      const ComparedLine &right);

} // namespace chrono_compare
