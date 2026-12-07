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

#include "formats/format_mask.h"

// --- Version ------------------------------------------------------------
// format_mask.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

bool isEverything(QStringView mask)
{
    return mask == QLatin1String("*") || mask == QLatin1String("*.*");
}

bool isPlainExtension(const QString& mask)
{
    if (!mask.startsWith(QLatin1String("*.")) || mask.size() < 3) {
        return false;
    }
    for (const QChar character : QStringView(mask).mid(2)) {
        if (QStringView(u"*?[]./").contains(character)) {
            return false;
        }
    }
    return true;
}

QString expressionOf(QString mask)
{
    QString prefix = QStringLiteral("(?:^|.*/)");
    if (mask.startsWith(QLatin1String(".../"))) {
        mask.remove(0, 4);
    } else if (mask.startsWith(QLatin1String("./"))) {
        mask.remove(0, 2);
    }
    // "*." means: no extension.
    const bool noDots = mask.endsWith(QLatin1Char('.'));
    if (noDots) {
        mask.chop(1);
    }
    const QString one = noDots ? QStringLiteral("[^/.]") : QStringLiteral("[^/]");
    QString result = prefix;
    for (qsizetype index = 0; index < mask.size(); ++index) {
        const QChar character = mask[index];
        const qsizetype close = character == QLatin1Char('[') ? mask.indexOf(QLatin1Char(']'), index + 2) : -1;
        if (character == QLatin1Char('*')) {
            result += one + QLatin1Char('*');
        } else if (character == QLatin1Char('?')) {
            result += one;
        } else if (close > 0) {
            QString set = mask.mid(index + 1, close - index - 1);
            const bool negated = set.size() > 1 && set[0] == QLatin1Char('!');
            if (negated) {
                set.remove(0, 1);
            }
            set.replace(QLatin1Char('\\'), QLatin1String("\\\\"))
                .replace(QLatin1Char('['), QLatin1String("\\["))
                .replace(QLatin1Char('^'), QLatin1String("\\^"));
            result += QLatin1Char('[') + (negated ? QStringLiteral("^/") : QString()) + set + QLatin1Char(']');
            index = close;
        } else {
            result += QRegularExpression::escape(QString(character));
        }
    }
    return QLatin1String("\\A") + result + QLatin1String("\\z");
}

bool coversFrom(QStringView general, QStringView specific)
{
    if (general.isEmpty()) {
        return specific.isEmpty();
    }
    if (general[0] == QLatin1Char('*')) {
        for (qsizetype skipped = 0; skipped <= specific.size(); ++skipped) {
            if (coversFrom(general.mid(1), specific.mid(skipped))) {
                return true;
            }
        }
        return false;
    }
    if (specific.isEmpty() || specific[0] == QLatin1Char('*')) {
        return false;
    }
    if (general[0] == QLatin1Char('?') || general[0] == specific[0]) {
        return coversFrom(general.mid(1), specific.mid(1));
    }
    return false;
}

bool oneCovers(const QString& general, const QString& specific)
{
    if (isEverything(general) || general == specific) {
        return true;
    }
    // Sets, folders, exceptions and "no extension" are only compared as they are written.
    for (const QString& mask : {general, specific}) {
        if (mask.contains(QLatin1Char('[')) || mask.contains(QLatin1Char('/')) || mask.endsWith(QLatin1Char('.'))
            || isEverything(mask) || mask.count(QLatin1Char('*')) > 4) {
            return false;
        }
    }
    return coversFrom(general, specific);
}

} // namespace

QStringList FormatMask::split(const QString& masks)
{
    QStringList result;
    static const QRegularExpression separators(QStringLiteral("[;\\r\\n]"));
    const QStringList parts = masks.split(separators, Qt::SkipEmptyParts);
    for (const QString& part : parts) {
        QString mask = part.trimmed();
        mask.replace(QLatin1Char('\\'), QLatin1Char('/'));
        if (!mask.isEmpty()) {
            result.append(mask);
        }
    }
    return result;
}

FormatMask::FormatMask(const QString& masks)
{
    const QStringList list = split(masks);
    for (const QString& mask : list) {
        const bool excluding = mask.startsWith(QLatin1Char('-')) && mask.size() > 1;
        if (!excluding && isEverything(mask)) {
            m_everything = true;
        } else if (!excluding && isPlainExtension(mask)) {
            m_extensions.insert(mask.mid(2).toCaseFolded());
        } else {
            const QRegularExpression expression(
                expressionOf(excluding ? mask.mid(1) : mask),
                QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
            if (expression.isValid()) {
                (excluding ? m_excluding : m_expressions).append(expression);
            }
        }
    }
}

bool FormatMask::matches(const QString& path) const
{
    for (const QRegularExpression& expression : m_excluding) {
        if (expression.match(path).hasMatch()) {
            return false;
        }
    }
    if (m_everything) {
        return true;
    }
    if (!m_extensions.isEmpty()) {
        const qsizetype dot = path.lastIndexOf(QLatin1Char('.'));
        if (dot >= 0 && m_extensions.contains(path.mid(dot + 1).toCaseFolded())) {
            return true;
        }
    }
    for (const QRegularExpression& expression : m_expressions) {
        if (expression.match(path).hasMatch()) {
            return true;
        }
    }
    return false;
}

bool FormatMask::covers(const QString& general, const QString& specific)
{
    const QStringList generalMasks = split(general.toCaseFolded());
    const QStringList specificMasks = split(specific.toCaseFolded());
    for (const QString& mask : generalMasks) {
        if (mask.startsWith(QLatin1Char('-'))) {
            return false;
        }
    }
    bool any = false;
    for (const QString& mask : specificMasks) {
        if (mask.startsWith(QLatin1Char('-'))) {
            continue;
        }
        any = true;
        bool covered = false;
        for (const QString& other : generalMasks) {
            covered = covered || oneCovers(other, mask);
        }
        if (!covered) {
            return false;
        }
    }
    return any;
}

} // namespace chrono_compare
