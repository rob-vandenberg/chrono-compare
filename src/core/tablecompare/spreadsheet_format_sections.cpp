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

#include "tablecompare/spreadsheet_format_sections.h"

#include <QLocale>

#include <algorithm>

// --- Version ------------------------------------------------------------
// spreadsheet_format_sections.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

using Kind = SpreadsheetFormatToken::Kind;

// [Red], [>100], [$EUR-407], [h]. Colors and calendars do not change what is shown here.
void readBrackets(SpreadsheetFormatSection& section, const QString& inside)
{
    const QString lower = inside.toLower();
    if (!lower.isEmpty() && QStringLiteral("hms").contains(lower.front())
        && lower == QString(lower.size(), lower.front())) {
        section.tokens.push_back({Kind::Elapsed, lower});
    } else if (inside.startsWith(u'$')) {
        section.tokens.push_back({Kind::Literal, inside.mid(1).section(u'-', 0, 0)});
    } else if (!inside.isEmpty() && QStringLiteral("<>=").contains(inside.front())) {
        const qsizetype length = inside.size() > 1 && QStringLiteral("=>").contains(inside.at(1)) ? 2 : 1;
        bool isNumber = false;
        section.limit = QLocale::c().toDouble(inside.mid(length), &isNumber);
        section.comparison = isNumber ? inside.left(length) : QString();
    }
}

} // namespace

bool SpreadsheetFormatSection::has(Kind kind) const
{
    return std::ranges::find(tokens, kind, &SpreadsheetFormatToken::kind) != tokens.end();
}

bool SpreadsheetFormatSection::isDate() const
{
    return has(Kind::Date) || has(Kind::Elapsed) || has(Kind::AmPm);
}

bool SpreadsheetFormatSection::accepts(double value) const
{
    return comparison.isEmpty() ? true
        : comparison == u"<"    ? value < limit
        : comparison == u"<="   ? value <= limit
        : comparison == u">"    ? value > limit
        : comparison == u">="   ? value >= limit
        : comparison == u"="    ? value == limit
                                : value != limit;
}

std::vector<SpreadsheetFormatSection> spreadsheetFormatSections(const QString& code)
{
    std::vector<SpreadsheetFormatSection> sections(1);
    for (qsizetype i = 0; i < code.size(); ++i) {
        std::vector<SpreadsheetFormatToken>& tokens = sections.back().tokens;
        const QChar character = code.at(i);
        const QChar lower = character.toLower();
        const QStringView rest = QStringView(code).mid(i);
        if (character == u'"') {
            const qsizetype end = code.indexOf(u'"', i + 1);
            const qsizetype last = end < 0 ? code.size() : end;
            tokens.push_back({Kind::Literal, code.mid(i + 1, last - i - 1)});
            i = last;
        } else if (character == u'\\') {
            tokens.push_back({Kind::Literal, code.mid(++i, 1)});
        } else if (character == u'_') {
            ++i; // room as wide as the next character
            tokens.push_back({Kind::Literal, QStringLiteral(" ")});
        } else if (character == u'*') {
            ++i; // the next character fills the cell
        } else if (character == u'[') {
            const qsizetype end = code.indexOf(u']', i);
            if (end < 0) {
                break;
            }
            readBrackets(sections.back(), code.mid(i + 1, end - i - 1));
            i = end;
        } else if (character == u';') {
            sections.emplace_back();
        } else if (character == u'0' || character == u'#' || character == u'?') {
            tokens.push_back({Kind::Digit, character});
        } else if (character == u'.') {
            tokens.push_back({Kind::Point, character});
        } else if (character == u',') {
            tokens.push_back({Kind::Comma, character});
        } else if (character == u'%') {
            tokens.push_back({Kind::Percent, character});
        } else if (character == u'@') {
            tokens.push_back({Kind::Text, character});
        } else if (character == u'/') {
            tokens.push_back({Kind::Fraction, character});
        } else if (rest.startsWith(u"E+", Qt::CaseInsensitive) || rest.startsWith(u"E-", Qt::CaseInsensitive)) {
            tokens.push_back({Kind::Exponent, rest.left(2).toString()});
            ++i;
        } else if (rest.startsWith(u"General", Qt::CaseInsensitive)) {
            tokens.push_back({Kind::General, {}});
            i += 6;
        } else if (rest.startsWith(u"AM/PM", Qt::CaseInsensitive)) {
            tokens.push_back({Kind::AmPm, QStringLiteral("AM/PM")});
            i += 4;
        } else if (rest.startsWith(u"A/P", Qt::CaseInsensitive)) {
            tokens.push_back({Kind::AmPm, QStringLiteral("A/P")});
            i += 2;
        } else if (QStringLiteral("ymdhs").contains(lower)) {
            qsizetype end = i;
            while (end < code.size() && code.at(end).toLower() == lower) {
                ++end;
            }
            tokens.push_back({Kind::Date, QString(end - i, lower)});
            i = end - 1;
        } else {
            tokens.push_back({Kind::Literal, character});
        }
    }
    return sections;
}

} // namespace chrono_compare
