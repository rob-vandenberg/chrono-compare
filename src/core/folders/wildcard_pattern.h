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

#include <QString>
#include <QStringList>

#include <vector>

// --- Version ------------------------------------------------------------
// wildcard_pattern.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// One name pattern: ? * [az] [a-z] [!az]. Safe to use from several threads.
class WildcardPattern
{
public:
    enum class Style {
        FileMask, // *.* matches every name; a closing period keeps ? and * off periods
        Plain     // only the wildcards
    };

    explicit WildcardPattern(const QString &pattern, Style style = Style::FileMask,
                             Qt::CaseSensitivity sensitivity = Qt::CaseInsensitive);

    bool matches(const QString &name) const;

    // As matches(); gives the text each wildcard stood for, in order.
    bool capture(const QString &name, QStringList *captured) const;

    // The pattern that matches exactly this name.
    static QString escaped(const QString &name);

    // Puts the captured texts in the place of the wildcards; a wildcard too many stays.
    QString filledIn(const QStringList &captured) const;

private:
    struct Token
    {
        enum class Kind { Text, One, Any, Set };
        Kind kind = Kind::Text;
        char32_t text = 0;
        bool negated = false;
        std::vector<std::pair<char32_t, char32_t>> ranges;
        QString source;

        bool isWildcard() const;
    };

    bool matchesOne(const Token &token, char32_t character) const;
    bool run(const std::vector<char32_t> &name, std::vector<std::pair<std::size_t, std::size_t>> *spans) const;

    std::vector<Token> tokens_;
    Qt::CaseSensitivity sensitivity_;
    bool everything_ = false;
    bool wildcardsStopAtPeriods_ = false;
};

} // namespace chrono_compare::folders
