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

#include "formats/format_line_weight.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// format_line_weight.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

FormatLineWeigher::FormatLineWeigher(const QList<FormatLineWeight>& weights)
{
    for (const FormatLineWeight& weight : weights) {
        m_weights.push_back({GrammarTextFinder({weight.text}, weight.regularExpression, weight.matchCase,
                                               GrammarTextFinder::Words::Anywhere),
                             weight.priority});
    }
    std::stable_sort(m_weights.begin(), m_weights.end(),
                     [](const Weight& left, const Weight& right) { return left.priority > right.priority; });
}

int FormatLineWeigher::weightOf(const QString& line) const
{
    if (m_weights.empty()) {
        return 0;
    }
    const QString readable = readableByGrammar(line);
    for (const Weight& weight : m_weights) {
        if (weight.finder.find(readable, 0).found()) {
            return weight.priority;
        }
    }
    return 0;
}

} // namespace chrono_compare
