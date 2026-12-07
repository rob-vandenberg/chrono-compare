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

#include "tablecompare/table_values.h"

#include <QDate>
#include <QLocale>

#include <algorithm>
#include <cmath>

// --- Version ------------------------------------------------------------
// table_values.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr qsizetype longestNumber = 64;
constexpr qsizetype longestDate = 40;

bool isDigit(QChar character)
{
    return character >= u'0' && character <= u'9';
}

bool isDigits(QStringView text)
{
    return !text.isEmpty() && std::ranges::all_of(text, isDigit);
}

// A time of day in seconds: 14:30, 14:30:15, 14:30:15.250, 2:30 PM.
std::optional<qint64> timeOf(QStringView text)
{
    text = text.trimmed();
    int afternoon = -1;
    if (text.endsWith(u"AM", Qt::CaseInsensitive) || text.endsWith(u"PM", Qt::CaseInsensitive)) {
        afternoon = text.endsWith(u"PM", Qt::CaseInsensitive) ? 1 : 0;
        text = text.chopped(2).trimmed();
    } else if (text.endsWith(u'Z')) {
        text = text.chopped(1);
    }
    const QList<QStringView> parts = text.split(u':');
    if (parts.size() < 2 || parts.size() > 3 || !isDigits(parts.at(0)) || !isDigits(parts.at(1))
        || parts.at(0).size() > 2 || parts.at(1).size() > 2) {
        return std::nullopt;
    }
    qint64 hours = parts.at(0).toInt();
    const qint64 minutes = parts.at(1).toInt();
    qint64 seconds = 0;
    if (parts.size() == 3) {
        const QStringView whole = parts.at(2).left(parts.at(2).indexOf(u'.') < 0 ? parts.at(2).size()
                                                                                : parts.at(2).indexOf(u'.'));
        if (!isDigits(whole) || whole.size() > 2) {
            return std::nullopt;
        }
        seconds = whole.toInt();
    }
    if (afternoon >= 0) {
        if (hours < 1 || hours > 12) {
            return std::nullopt;
        }
        hours = hours % 12 + 12 * afternoon;
    }
    if (hours > 24 || minutes > 59 || seconds > 60) {
        return std::nullopt;
    }
    return hours * 3600 + minutes * 60 + seconds;
}

} // namespace

TableValueReader::TableValueReader(const TableFormatSettings& settings)
    : m_decimal(settings.decimalSeparator)
    , m_thousands(settings.thousandsSeparator)
    , m_order(settings.dateOrder)
    , m_dateSeparator(settings.dateSeparator)
{
    if (!settings.useSystemRegion) {
        return;
    }
    using Order = TableFormatSettings::DateOrder;
    const QLocale locale;
    m_decimal = locale.decimalPoint();
    m_thousands = locale.groupSeparator();
    const QString format = locale.dateFormat(QLocale::ShortFormat);
    const qsizetype day = format.indexOf(u'd');
    const qsizetype month = format.indexOf(u'M');
    const qsizetype year = format.indexOf(u'y');
    m_order = year < month ? Order::YearMonthDay : day < month ? Order::DayMonthYear : Order::MonthDayYear;
    const auto separator = std::ranges::find_if(format, [](QChar c) { return !c.isLetter() && !c.isSpace(); });
    m_dateSeparator = separator == format.end() ? QStringLiteral("/") : QString(*separator);
}

std::optional<double> TableValueReader::number(QStringView text) const
{
    text = text.trimmed();
    if (text.isEmpty() || text.size() > longestNumber) {
        return std::nullopt;
    }
    QString plain;
    qsizetype i = 0;
    if (text.at(0) == u'-' || text.at(0) == u'+' || text.at(0) == QChar(0x2212)) {
        if (text.at(0) != u'+') {
            plain += u'-';
        }
        ++i;
    }
    qsizetype digits = 0;
    qsizetype sinceGroup = -1; // digits since a thousands separator; -1: none yet
    const qsizetype firstDigit = i;
    bool inFraction = false;
    while (i < text.size()) {
        const QChar character = text.at(i);
        const QStringView rest = text.mid(i);
        if (isDigit(character)) {
            plain += character;
            ++digits;
            sinceGroup += !inFraction && sinceGroup >= 0 ? 1 : 0;
            ++i;
        } else if (!inFraction && !m_decimal.isEmpty() && rest.startsWith(m_decimal)) {
            if (sinceGroup >= 0 && sinceGroup != 3) {
                return std::nullopt;
            }
            sinceGroup = -1;
            plain += u'.';
            inFraction = true;
            i += m_decimal.size();
        } else if (!inFraction && digits > 0 && !m_thousands.isEmpty() && rest.startsWith(m_thousands)) {
            if ((sinceGroup >= 0 && sinceGroup != 3) || (sinceGroup < 0 && digits > 3)) {
                return std::nullopt;
            }
            sinceGroup = 0;
            i += m_thousands.size();
        } else if ((character == u'e' || character == u'E') && digits > 0) {
            plain += u'e';
            ++i;
            if (i < text.size() && (text.at(i) == u'-' || text.at(i) == u'+')) {
                plain += text.at(i++);
            }
            if (!isDigits(text.mid(i))) {
                return std::nullopt;
            }
            plain += text.mid(i);
            i = text.size();
        } else {
            return std::nullopt;
        }
    }
    if (digits == 0 || (sinceGroup >= 0 && sinceGroup != 3)) {
        return std::nullopt;
    }
    if (text.at(firstDigit) == u'0' && firstDigit + 1 < text.size() && isDigit(text.at(firstDigit + 1))) {
        return std::nullopt;
    }
    bool ok = false;
    const double value = plain.toDouble(&ok);
    return ok && std::isfinite(value) ? std::optional(value) : std::nullopt;
}

std::optional<qint64> TableValueReader::date(QStringView text) const
{
    text = text.trimmed();
    if (text.size() < 6 || text.size() > longestDate || !isDigit(text.at(0))) {
        return std::nullopt;
    }
    qsizetype end = text.indexOf(u' ');
    if (end < 0) {
        end = text.indexOf(u'T');
    }
    const QStringView day = end < 0 ? text : text.left(end);
    qint64 seconds = 0;
    if (end >= 0) {
        const std::optional<qint64> time = timeOf(text.mid(end + 1));
        if (!time) {
            return std::nullopt;
        }
        seconds = *time;
    }
    using Order = TableFormatSettings::DateOrder;
    Order order = m_order;
    QList<QStringView> parts = m_dateSeparator.isEmpty() ? QList<QStringView>{day} : day.split(m_dateSeparator);
    if (parts.size() != 3 || (parts.at(0).size() == 4 && m_dateSeparator == QLatin1String("-"))) {
        // The international way of writing is understood everywhere.
        parts = day.split(u'-');
        order = Order::YearMonthDay;
        if (parts.size() != 3 || parts.at(0).size() != 4) {
            return std::nullopt;
        }
    }
    if (!std::ranges::all_of(parts, isDigits)) {
        return std::nullopt;
    }
    const int yearPart = order == Order::YearMonthDay ? 0 : 2;
    const int monthPart = order == Order::MonthDayYear ? 0 : 1;
    const int dayPart = 3 - yearPart - monthPart;
    int year = parts.at(yearPart).toInt();
    if (parts.at(yearPart).size() == 2) {
        year += year < 50 ? 2000 : 1900;
    }
    const QDate date(year, parts.at(monthPart).toInt(), parts.at(dayPart).toInt());
    if (!date.isValid()) {
        return std::nullopt;
    }
    return date.toJulianDay() * 86400 + seconds;
}

} // namespace chrono_compare
