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

#include "formats/grammar_text_finder.h"

#include <QList>
#include <QString>

#include <vector>

// --- Version ------------------------------------------------------------
// format_line_weight.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// Lines with this text are lined up before others when files are aligned.
struct FormatLineWeight
{
    QString text;
    bool regularExpression = false;
    bool matchCase = false;
    int priority = 1; // 1 to 100; higher goes first

    bool operator==(const FormatLineWeight& other) const = default;
};

// Line weights made ready for use; safe from several threads at once.
class FormatLineWeigher
{
public:
    FormatLineWeigher() = default;
    explicit FormatLineWeigher(const QList<FormatLineWeight>& weights);

    bool isEmpty() const { return m_weights.empty(); }
    // The highest priority of what the line holds; 0 when it holds none.
    int weightOf(const QString& line) const;

private:
    struct Weight
    {
        GrammarTextFinder finder;
        int priority = 0;
    };
    std::vector<Weight> m_weights;
};

} // namespace chrono_compare
