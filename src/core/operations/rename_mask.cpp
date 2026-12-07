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

#include "operations/rename_mask.h"

#include <QCoreApplication>
#include <QRegularExpression>

#include <algorithm>
#include <iterator>

// --- Version ------------------------------------------------------------
// rename_mask.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

constexpr QChar one = u'?';
constexpr QChar many = u'*';

bool isWildcard(QChar character)
{
    return character == one || character == many;
}

// The name before its extension, or the extension with its period.
QString partOf(const QString& name, bool extension)
{
    const qsizetype period = name.lastIndexOf(u'.');
    if (period <= 0)
        return extension ? QString() : name;
    return extension ? name.sliced(period) : name.first(period);
}

bool alikeAt(const QStringList& parts, qsizetype place, bool fromEnd)
{
    const auto characterOf = [&](const QString& part) { return part.at(fromEnd ? part.size() - 1 - place : place); };
    const QChar character = characterOf(parts.first());
    return std::all_of(parts.begin(), parts.end(),
                       [&](const QString& part) { return characterOf(part) == character; });
}

// Adds the overlap of one part to the mask, and to each name's captures what its wildcards stand for.
void addOverlap(const QStringList& parts, QString& mask, QList<QStringList>& captures)
{
    const auto [shortest, longest] = std::minmax_element(
        parts.begin(), parts.end(), [](const QString& a, const QString& b) { return a.size() < b.size(); });
    const QString& first = parts.first();
    const auto addCommon = [&](QChar character) {
        mask += character;
        // A name may hold these characters: then they stand for themselves.
        if (isWildcard(character)) {
            for (QStringList& captured : captures)
                captured.append(character);
        }
    };

    if (shortest->size() == longest->size()) {
        for (qsizetype place = 0; place < first.size(); ++place) {
            if (alikeAt(parts, place, false)) {
                addCommon(first.at(place));
                continue;
            }
            mask += one;
            for (qsizetype i = 0; i < parts.size(); ++i)
                captures[i].append(parts.at(i).at(place));
        }
        return;
    }

    // Each name keeps at least one character for the asterisk, as far as it has one.
    const qsizetype room = std::max<qsizetype>(shortest->size() - 1, 0);
    qsizetype before = 0;
    while (before < room && alikeAt(parts, before, false))
        ++before;
    qsizetype after = 0;
    while (before + after < room && alikeAt(parts, after, true))
        ++after;
    for (qsizetype place = 0; place < before; ++place)
        addCommon(first.at(place));
    mask += many;
    for (qsizetype i = 0; i < parts.size(); ++i)
        captures[i].append(parts.at(i).sliced(before, parts.at(i).size() - before - after));
    for (qsizetype place = first.size() - after; place < first.size(); ++place)
        addCommon(first.at(place));
}

QString overlap(const QStringList& names, QList<QStringList>& captures)
{
    captures = QList<QStringList>(names.size());
    QString mask;
    for (const bool extension : {false, true}) {
        QStringList parts;
        for (const QString& name : names)
            parts.append(partOf(name, extension));
        addOverlap(parts, mask, captures);
    }
    return mask;
}

QString wildcardsOf(const QString& mask)
{
    QString result;
    std::copy_if(mask.begin(), mask.end(), std::back_inserter(result), isWildcard);
    return result;
}

QString asDosWould(const QString& old, const QString& mask)
{
    QString result;
    qsizetype place = 0;
    for (const QChar character : mask) {
        if (character == many) {
            result += old.sliced(std::min(place, old.size()));
            place = old.size();
            continue;
        }
        if (character != one)
            result += character;
        else if (place < old.size())
            result += old.at(place);
        ++place;
    }
    return result;
}

class RenameText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::operations::RenameText)

public:
    static QString wrongExpression(const QString& reason, qsizetype place)
    {
        return tr("%1 (at character %2)").arg(reason).arg(place + 1);
    }
};

} // namespace

QString overlapMask(const QStringList& names)
{
    if (names.isEmpty())
        return {};
    QList<QStringList> captures;
    return overlap(names, captures);
}

QStringList namesFromMask(const QStringList& names, const QString& newMask)
{
    if (names.isEmpty())
        return {};
    QList<QStringList> captures;
    const bool sameWildcards = wildcardsOf(overlap(names, captures)) == wildcardsOf(newMask);
    QStringList result;
    for (qsizetype i = 0; i < names.size(); ++i) {
        const QString& name = names.at(i);
        if (!sameWildcards) {
            QString extension = asDosWould(partOf(name, true), partOf(newMask, true));
            // "*.*" on a name without an extension leaves no period behind.
            if (extension == QLatin1String(".") && partOf(name, true).isEmpty())
                extension.clear();
            result.append(asDosWould(partOf(name, false), partOf(newMask, false)) + extension);
            continue;
        }
        QString made;
        qsizetype next = 0;
        for (const QChar character : newMask) {
            if (isWildcard(character))
                made += captures.at(i).at(next++);
            else
                made += character;
        }
        result.append(made);
    }
    return result;
}

std::optional<QStringList> namesFromExpression(const QStringList& names, const QString& expression,
                                               const QString& replacement, QString* error)
{
    const QRegularExpression pattern(expression);
    if (!pattern.isValid()) {
        if (error)
            *error = RenameText::wrongExpression(pattern.errorString(), pattern.patternErrorOffset());
        return std::nullopt;
    }
    QStringList result;
    for (const QString& name : names) {
        const QRegularExpressionMatch match = pattern.match(name);
        if (!match.hasMatch()) {
            result.append(name);
            continue;
        }
        QString made;
        for (qsizetype i = 0; i < replacement.size(); ++i) {
            const QChar character = replacement.at(i);
            const QChar next = i + 1 < replacement.size() ? replacement.at(i + 1) : QChar();
            if ((character == u'$' || character == u'\\') && next >= u'0' && next <= u'9') {
                made += match.captured(next.digitValue());
                ++i;
            } else {
                made += character;
            }
        }
        result.append(name.first(match.capturedStart()) + made + name.sliced(match.capturedEnd()));
    }
    return result;
}

bool isValidFileName(const QString& name)
{
    return !name.isEmpty() && name != QLatin1String(".") && name != QLatin1String("..") && !name.contains(u'/')
        && !name.contains(QChar(u'\0'));
}

} // namespace chrono_compare::operations
