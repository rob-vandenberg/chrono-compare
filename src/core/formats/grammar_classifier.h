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

#include "formats/grammar.h"
#include "formats/grammar_text_finder.h"

#include <vector>

// --- Version ------------------------------------------------------------
// grammar_classifier.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// What goes on from one line into the next. A default one is the start of a file.
struct GrammarState
{
    int item = -1;          // the item that has not ended yet
    int remainingLines = 0; // of a Lines item

    bool operator==(const GrammarState& other) const = default;
};

// A piece of a line that belongs to an element. Positions are in UTF-16 units.
struct GrammarRun
{
    qsizetype start = 0;
    qsizetype length = 0;
    int item = -1;    // in the grammar
    int element = -1; // in GrammarClassifier::elementNames()

    bool operator==(const GrammarRun& other) const = default;
};

struct ClassifiedLine
{
    // In order, without overlap. What is in none of them is "everything else".
    std::vector<GrammarRun> runs;
    GrammarState next; // the state at the start of the next line
};

// A grammar made ready for use. Classifying is safe from several threads at once.
class GrammarClassifier
{
public:
    GrammarClassifier() = default;
    explicit GrammarClassifier(const Grammar& grammar);

    const QStringList& elementNames() const { return m_elementNames; }
    const Grammar& grammar() const { return m_grammar; }
    bool isEmpty() const { return m_grammar.isEmpty(); }

    ClassifiedLine classify(const QString& line, GrammarState state, bool isFirstLine) const;

private:
    struct Item
    {
        GrammarTextFinder start;
        GrammarTextFinder end;
        QChar escape;
        bool hasEscape = false;
        bool endIsEscape = false;
        int element = -1;
    };
    struct Line;

    qsizetype findEnd(const Line& line, int item, qsizetype from, bool& ended) const;
    GrammarFoundText findStart(const Line& line, int item, qsizetype from) const;
    void classifyText(const Line& line, qsizetype from, ClassifiedLine& result) const;
    void overlayColumns(const Line& line, std::vector<GrammarRun>& runs) const;
    int startedLines(const QString& line, int beforeItem, bool isFirstLine) const;

    Grammar m_grammar;
    QStringList m_elementNames;
    std::vector<Item> m_items;
    bool m_hasColumns = false;
};

} // namespace chrono_compare
