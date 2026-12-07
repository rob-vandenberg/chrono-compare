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

#include "text/text_decorations.h"
#include "textdocument/comparison_rows.h"

#include <QCache>

#include <memory>

// --- Version ------------------------------------------------------------
// comparison_decorator.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// Colors the rows of one side of a text comparison.
class ComparisonDecorator : public TextDecorator
{
    Q_OBJECT

public:
    enum ButtonId { CopySection };

    struct Options
    {
        bool ignoreUnimportant = false;
        bool useOrphanColor = false;
        bool linesAreIndependent = false; // each line is its own section
        bool copyButtons = true;          // off when the other side cannot be changed
    };

    ComparisonDecorator(const AlignedRows& rows, CompareSide side, QObject* parent = nullptr);

    // Set before the rows that were made from it.
    void setComparison(std::shared_ptr<const TextComparison> comparison);
    void setOptions(const Options& options);

    RowDecoration decoration(int row) const override;

private:
    DifferenceKind kindOf(int row) const;
    const QList<LineDifference>& differencesOf(int source) const;

    const AlignedRows& m_rows;
    CompareSide m_side;
    Options m_options;
    std::shared_ptr<const TextComparison> m_comparison;
    mutable QCache<int, QList<LineDifference>> m_differences{300};
};

} // namespace chrono_compare
