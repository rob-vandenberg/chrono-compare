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

#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QStringView>

// --- Version ------------------------------------------------------------
// grammar_text_finder.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

struct GrammarFoundText
{
    qsizetype start = -1;
    qsizetype length = 0;

    bool found() const { return start >= 0; }
    qsizetype end() const { return start + length; }
};

// Finds a text, a list of tokens or a regular expression in a line. Token
// lists match whole words only: "if" is not found in "iffy".
class GrammarTextFinder
{
public:
    enum class Words { Anywhere, Whole };

    // An expression that is not valid finds nothing.
    GrammarTextFinder() = default;
    GrammarTextFinder(const QStringList& texts, bool regularExpression, bool matchCase, Words words);

    // The first place at or after from where one of the texts stands; a match is never empty.
    GrammarFoundText find(const QString& line, qsizetype from) const;
    bool isEmpty() const { return m_tokens.isEmpty() && m_expressions.isEmpty(); }

private:
    GrammarFoundText findToken(const QString& line, qsizetype from) const;

    bool m_matchCase = true;
    bool m_wholeWords = false;
    QHash<char16_t, QStringList> m_tokens; // by first character (folded when case does not matter), longest first
    QList<QRegularExpression> m_expressions;
};

// The line as regular expressions can read it: unpaired surrogates, which
// stand for bytes the encoding could not read, replaced one for one.
QString readableByGrammar(const QString& line);

} // namespace chrono_compare
