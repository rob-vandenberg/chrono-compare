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

#include "wildcard_pattern.h"

#include <QChar>

#include <optional>

// --- Version ------------------------------------------------------------
// wildcard_pattern.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

std::vector<char32_t> characters(const QString &text)
{
    const QList<uint> codes = text.toUcs4();
    return {codes.cbegin(), codes.cend()};
}

char32_t folded(char32_t character, Qt::CaseSensitivity sensitivity)
{
    return sensitivity == Qt::CaseSensitive ? character : QChar::toCaseFolded(character);
}

QString text(const std::vector<char32_t> &codes, std::size_t from, std::size_t to)
{
    return QString::fromUcs4(codes.data() + from, static_cast<qsizetype>(to - from));
}

} // namespace

// A set of one character is how a wildcard character itself is written.
bool WildcardPattern::Token::isWildcard() const
{
    const bool literal = kind == Kind::Set && !negated && ranges.size() == 1
                         && ranges.front().first == ranges.front().second;
    return kind != Kind::Text && !literal;
}

WildcardPattern::WildcardPattern(const QString &pattern, Style style, Qt::CaseSensitivity sensitivity)
    : sensitivity_(sensitivity)
{
    QString source = pattern;
    if (style == Style::FileMask) {
        everything_ = source == QLatin1String("*.*") || source == QLatin1String("*");
        if (source.size() > 1 && source.endsWith(QLatin1Char('.'))) {
            wildcardsStopAtPeriods_ = true;
            source.chop(1);
        }
    }
    const std::vector<char32_t> codes = characters(source);
    for (std::size_t i = 0; i < codes.size(); ++i) {
        Token token;
        token.text = codes[i];
        token.source = text(codes, i, i + 1);
        if (codes[i] == U'?') {
            token.kind = Token::Kind::One;
        } else if (codes[i] == U'*') {
            token.kind = Token::Kind::Any;
        } else if (codes[i] == U'[') {
            std::size_t at = i + 1;
            const bool negated = at < codes.size() && codes[at] == U'!';
            if (negated)
                ++at;
            const std::size_t first = at;
            while (at < codes.size() && (codes[at] != U']' || at == first))
                ++at;
            // Without a closing bracket it is an ordinary character.
            if (at < codes.size()) {
                token.kind = Token::Kind::Set;
                token.negated = negated;
                for (std::size_t j = first; j < at; ++j) {
                    const bool range = j + 2 < at && codes[j + 1] == U'-';
                    token.ranges.emplace_back(codes[j], range ? codes[j + 2] : codes[j]);
                    if (range)
                        j += 2;
                }
                token.source = text(codes, i, at + 1);
                i = at;
            }
        }
        tokens_.push_back(std::move(token));
    }
}

bool WildcardPattern::matchesOne(const Token &token, char32_t character) const
{
    switch (token.kind) {
    case Token::Kind::Text:
        return folded(token.text, sensitivity_) == folded(character, sensitivity_);
    case Token::Kind::One:
    case Token::Kind::Any:
        return !(wildcardsStopAtPeriods_ && character == U'.');
    case Token::Kind::Set:
        break;
    }
    const auto inSet = [&token](char32_t wanted) {
        for (const auto &[from, to] : token.ranges) {
            if (wanted >= from && wanted <= to)
                return true;
        }
        return false;
    };
    bool found = inSet(character);
    if (sensitivity_ == Qt::CaseInsensitive)
        found = found || inSet(QChar::toLower(character)) || inSet(QChar::toUpper(character));
    return found != token.negated;
}

bool WildcardPattern::run(const std::vector<char32_t> &name,
                          std::vector<std::pair<std::size_t, std::size_t>> *spans) const
{
    std::vector<std::pair<std::size_t, std::size_t>> places(tokens_.size());
    std::size_t token = 0;
    std::size_t at = 0;
    std::optional<std::size_t> star;
    while (at < name.size() || token < tokens_.size()) {
        if (token < tokens_.size()) {
            if (tokens_[token].kind == Token::Kind::Any) {
                star = token;
                places[token++] = {at, at};
                continue;
            }
            if (at < name.size() && matchesOne(tokens_[token], name[at])) {
                places[token++] = {at, at + 1};
                ++at;
                continue;
            }
        }
        // Only the last star has to be widened: an earlier one took the least it could.
        if (!star || places[*star].second >= name.size()
            || !matchesOne(tokens_[*star], name[places[*star].second]))
            return false;
        at = ++places[*star].second;
        token = *star + 1;
    }
    if (spans) {
        for (std::size_t i = 0; i < tokens_.size(); ++i) {
            if (tokens_[i].isWildcard())
                spans->push_back(places[i]);
        }
    }
    return true;
}

bool WildcardPattern::matches(const QString &name) const
{
    return everything_ || run(characters(name), nullptr);
}

bool WildcardPattern::capture(const QString &name, QStringList *captured) const
{
    const std::vector<char32_t> codes = characters(name);
    std::vector<std::pair<std::size_t, std::size_t>> spans;
    if (!run(codes, &spans))
        return false;
    captured->clear();
    for (const auto &[from, to] : spans)
        captured->append(text(codes, from, to));
    return true;
}

QString WildcardPattern::escaped(const QString &name)
{
    QString result;
    for (const QChar character : name) {
        const bool special = character == QLatin1Char('[') || character == QLatin1Char('*')
                             || character == QLatin1Char('?');
        if (special)
            result.append(QLatin1Char('['));
        result.append(character);
        if (special)
            result.append(QLatin1Char(']'));
    }
    return result;
}

QString WildcardPattern::filledIn(const QStringList &captured) const
{
    QString result;
    qsizetype next = 0;
    for (const Token &token : tokens_) {
        if (token.isWildcard() && next < captured.size())
            result += escaped(captured.at(next++));
        else
            result += token.source;
    }
    return result;
}

} // namespace chrono_compare::folders
