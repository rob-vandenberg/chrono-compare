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

#include "formats/grammar_line_states.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// grammar_line_states.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

GrammarLineStates::GrammarLineStates(std::shared_ptr<const GrammarClassifier> classifier, LineText lineText)
    : m_classifier(std::move(classifier)), m_lineText(std::move(lineText))
{
    reset();
}

void GrammarLineStates::reset()
{
    m_states.assign(1, GrammarState());
    m_validTo = 0;
    m_firstUntouched = 0;
}

void GrammarLineStates::linesChanged(qsizetype first, qsizetype removed, qsizetype inserted)
{
    const auto known = static_cast<qsizetype>(m_states.size());
    // The state at the start of the first changed line stays what it was; the
    // states of the lines after the edit move along with their lines. The line
    // right after it is gone through again: it may have become, or been, the first.
    const qsizetype untouched = first + inserted + 1;
    const bool allValid = m_validTo == known - 1;
    if (allValid || m_firstUntouched <= first) {
        m_firstUntouched = untouched;
    } else {
        m_firstUntouched = std::max(untouched, m_firstUntouched + inserted - removed);
    }
    if (first + 1 < known) {
        const auto begin = m_states.begin() + first + 1;
        m_states.erase(begin, m_states.begin() + std::min(known, first + 1 + removed));
        m_states.insert(m_states.begin() + first + 1, static_cast<std::size_t>(inserted), GrammarState());
    }
    m_validTo = std::min(m_validTo, first);
}

bool GrammarLineStates::prepare(qsizetype line, std::stop_token stop)
{
    while (m_validTo < line) {
        if (stop.stop_requested()) {
            return false;
        }
        const qsizetype current = m_validTo;
        const GrammarState next
            = m_classifier->classify(m_lineText(current), m_states[static_cast<std::size_t>(current)], current == 0)
                  .next;
        ++m_linesGoneThrough;
        const qsizetype following = current + 1;
        if (following < static_cast<qsizetype>(m_states.size())) {
            const bool same = m_states[static_cast<std::size_t>(following)] == next;
            m_states[static_cast<std::size_t>(following)] = next;
            if (same && following >= m_firstUntouched) {
                // From here on nothing changed: every state known before is right again.
                m_validTo = static_cast<qsizetype>(m_states.size()) - 1;
                continue;
            }
        } else {
            m_states.push_back(next);
        }
        m_validTo = following;
    }
    return true;
}

ClassifiedLine GrammarLineStates::classify(qsizetype line)
{
    prepare(line);
    return m_classifier->classify(m_lineText(line), m_states[static_cast<std::size_t>(line)], line == 0);
}

} // namespace chrono_compare
