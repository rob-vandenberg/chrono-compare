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

#include "formats/grammar_classifier.h"

#include <functional>
#include <memory>
#include <stop_token>
#include <vector>

// --- Version ------------------------------------------------------------
// grammar_line_states.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// Remembers the state at the start of every line of one text, so that a line
// can be classified without going through the whole text again, also after
// an edit: only the lines an edit really changes are gone through again.
// For one thread at a time.
class GrammarLineStates
{
public:
    using LineText = std::function<QString(qsizetype line)>;

    GrammarLineStates(std::shared_ptr<const GrammarClassifier> classifier, LineText lineText);

    // Lines first .. first + removed - 1 were replaced by inserted lines.
    void linesChanged(qsizetype first, qsizetype removed, qsizetype inserted);
    void reset();
    // Goes through the text up to this line; false when stopped.
    bool prepare(qsizetype line, std::stop_token stop = {});
    ClassifiedLine classify(qsizetype line);

    // The lines gone through so far, to see the cost of an edit.
    qsizetype linesGoneThrough() const { return m_linesGoneThrough; }

private:
    std::shared_ptr<const GrammarClassifier> m_classifier;
    LineText m_lineText;
    std::vector<GrammarState> m_states; // at the start of line 0, 1, ...
    qsizetype m_validTo = 0;            // the last line whose state is known to be right
    qsizetype m_firstUntouched = 0;     // the first line after the last edit
    qsizetype m_linesGoneThrough = 0;
};

} // namespace chrono_compare
