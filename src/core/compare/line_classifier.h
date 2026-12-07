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

#include "text_compare_settings.h"

#include <QRegularExpression>

#include <vector>

// --- Version ------------------------------------------------------------
// line_classifier.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

// One character as it takes part in the comparison. After a replacement it may
// stand for a longer or shorter part of the line.
struct LineCharacter
{
    char16_t compared = 0; // case-folded where case does not matter
    bool important = true;
    int start = 0;
    int length = 1;
    int replacement = -1; // index in LineCharacters::replacements
};

struct AppliedReplacement
{
    QString original;
    bool onItsSide = true; // false: the rule searches only the other side
};

struct LineCharacters
{
    std::vector<LineCharacter> characters;
    std::vector<AppliedReplacement> replacements;
};

// Applies the importance settings and the text replacements to single lines.
// Built once per comparison; afterwards it is only read.
class LineClassifier
{
public:
    LineClassifier(const ImportanceSettings &importance, const QList<TextReplacement> &replacements);

    const ImportanceSettings &importance() const { return m_importance; }
    bool hasReplacements() const { return !m_rules.empty(); }

    // The important text of the line. Two lines with equal keys differ at most
    // in an unimportant way.
    QString key(const QString &line, const QList<ElementRange> &elements, CompareSide side, bool replace) const;

    LineCharacters characters(const QString &line, const QList<ElementRange> &elements, CompareSide side,
                              bool replace) const;

private:
    struct Rule
    {
        QRegularExpression expression;
        QString replaceWith;
        bool isExpression = false;
        ReplacementSide side = ReplacementSide::Left;
    };
    struct Piece
    {
        int start = 0;
        int length = 0;
        QString text;
        bool onItsSide = true;
    };

    std::vector<Piece> pieces(const QString &line, CompareSide side) const;
    template<typename Visitor>
    void walk(const QString &line, const QList<ElementRange> &elements, const std::vector<Piece> &pieces,
              Visitor visit) const;

    ImportanceSettings m_importance;
    std::vector<Rule> m_rules;
};

} // namespace chrono_compare
