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

#include "tablecompare/spreadsheet_number_format.h"

#include "tablecompare/spreadsheet_decimal.h"
#include "tablecompare/spreadsheet_format_sections.h"

#include <QDateTime>
#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>

// --- Version ------------------------------------------------------------
// spreadsheet_number_format.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

using Kind = SpreadsheetFormatToken::Kind;
using Tokens = std::vector<SpreadsheetFormatToken>;

constexpr qsizetype longestFormat = 1000;
constexpr int mostPlaces = 30;
constexpr double secondsOfDay = 86400;
constexpr double firstDayAfter9999 = 2958466;

QString generalNumber(double value, const TableValueReader& region)
{
    const double size = std::abs(value);
    QString text;
    if (size != 0 && (size >= 1e15 || size < 1e-9)) {
        text = QString::number(value, 'g', 6).toUpper();
    } else {
        const SpreadsheetDecimal decimal(size);
        QString after = decimal.afterPoint(std::clamp(SpreadsheetDecimal::significantDigits - decimal.exponent, 0, 24));
        while (after.endsWith(u'0')) {
            after.chop(1);
        }
        text = decimal.beforePoint();
        text = (value < 0 ? QStringLiteral("-") : QString()) + (text.isEmpty() ? QStringLiteral("0") : text)
            + (after.isEmpty() ? QString() : u'.' + after);
    }
    return text.replace(u'.', region.decimalSeparator());
}

// The digits put on the places from `from` to `to`; what has no place of its own stands at the first one.
QString filledPlaces(const Tokens& tokens, size_t from, size_t to, const QString& digits, const QString& separator)
{
    qsizetype places = 0;
    for (size_t i = from; i < to; ++i) {
        places += tokens[i].kind == Kind::Digit ? 1 : 0;
    }
    QString result;
    qsizetype place = 0;
    qsizetype used = 0;
    for (size_t i = from; i < to; ++i) {
        const SpreadsheetFormatToken& token = tokens[i];
        if (token.kind != Kind::Digit) {
            result += token.kind == Kind::Literal || token.kind == Kind::Percent ? token.text : QString();
            continue;
        }
        ++place;
        const qsizetype left = places - place; // places after this one
        const qsizetype take = std::max<qsizetype>(0, digits.size() - used - left);
        QString shown = digits.mid(used, take);
        used += take;
        if (shown.isEmpty()) {
            shown = token.text == u"0" ? QStringLiteral("0") : token.text == u"?" ? QStringLiteral(" ") : QString();
        }
        for (qsizetype digit = 0; digit < shown.size(); ++digit) {
            const qsizetype after = left + shown.size() - digit - 1;
            result += shown.at(digit);
            if (after > 0 && after % 3 == 0 && shown.at(digit).isDigit()) {
                result += separator;
            }
        }
    }
    return result;
}

// The places after the point; '#' shows no zeros at the end.
QString filledFraction(const Tokens& tokens, size_t from, size_t to, const QString& digits)
{
    qsizetype lastShown = digits.size();
    while (lastShown > 0 && digits.at(lastShown - 1) == u'0') {
        --lastShown;
    }
    QString result;
    qsizetype place = 0;
    for (size_t i = from; i < to; ++i) {
        if (tokens[i].kind == Kind::Literal || tokens[i].kind == Kind::Percent) {
            result += tokens[i].text;
        } else if (tokens[i].kind == Kind::Digit && place < digits.size()) {
            if (tokens[i].text == u"0" || place < lastShown) {
                result += digits.at(place);
            } else if (tokens[i].text == u"?") {
                result += u' ';
            }
            ++place;
        }
    }
    return result;
}

QString plainNumber(const Tokens& tokens, double value, const TableValueReader& region)
{
    const auto exponentAt = std::ranges::find(tokens, Kind::Exponent, &SpreadsheetFormatToken::kind);
    const size_t exponent = size_t(exponentAt - tokens.begin());
    const size_t point = size_t(std::find_if(tokens.begin(), exponentAt, [](const auto& token) {
                                    return token.kind == Kind::Point;
                                }) - tokens.begin()); // `exponent` when there is none
    size_t firstDigit = exponent;
    size_t lastDigit = 0;
    int wholePlaces = 0;
    int places = 0;
    for (size_t i = 0; i < exponent; ++i) {
        if (tokens[i].kind == Kind::Digit) {
            firstDigit = std::min(firstDigit, i);
            lastDigit = i;
            ++(i < point ? wholePlaces : places);
        } else if (tokens[i].kind == Kind::Percent) {
            value *= 100;
        }
    }
    places = std::min(places, mostPlaces);
    bool thousands = false;
    for (size_t i = firstDigit; i < exponent; ++i) {
        if (tokens[i].kind != Kind::Comma) {
            continue;
        }
        // Between digits it groups them; after the last one it divides by a thousand.
        size_t next = i;
        while (next < exponent && tokens[next].kind == Kind::Comma) {
            ++next;
        }
        if (i > lastDigit || next == point) {
            value /= 1000;
        } else {
            thousands = true;
        }
    }
    SpreadsheetDecimal decimal(value);
    int power = 0;
    if (exponent < tokens.size() && value != 0) {
        const int step = std::max(1, wholePlaces);
        power = int(std::floor(double(decimal.exponent - 1) / step)) * step;
        SpreadsheetDecimal rounded = decimal;
        rounded.exponent -= power;
        rounded.round(places);
        power += rounded.exponent > step ? step : 0; // 9.99 became 10.0
    }
    decimal.exponent -= power;
    decimal.round(places);

    QString result = filledPlaces(tokens, 0, point, decimal.beforePoint(),
                                  thousands ? region.thousandsSeparator() : QString());
    if (point < exponent) {
        result += region.decimalSeparator()
            + filledFraction(tokens, point + 1, exponent, decimal.afterPoint(places));
    }
    if (exponent < tokens.size()) {
        result += u'E';
        result += power < 0                                 ? QStringLiteral("-")
            : tokens[exponent].text.endsWith(QLatin1Char('+')) ? QStringLiteral("+")
                                                            : QString();
        result += filledPlaces(tokens, exponent + 1, tokens.size(), QString::number(std::abs(power)), {});
    }
    return result;
}

// 1.75 as 1 3/4
QString numberAsFraction(const Tokens& tokens, double value)
{
    const size_t stroke = size_t(std::ranges::find(tokens, Kind::Fraction, &SpreadsheetFormatToken::kind)
                                 - tokens.begin());
    size_t places = 0;
    QString fixed;
    for (size_t i = stroke + 1; i < tokens.size(); ++i) {
        if (tokens[i].kind == Kind::Digit && tokens[i].text != u"0") {
            ++places;
        } else if (tokens[i].kind == Kind::Digit || tokens[i].kind == Kind::Literal) {
            fixed += tokens[i].text;
        }
    }
    // With a whole number in front: digits, something else, digits, the stroke.
    size_t i = stroke;
    while (i > 0 && tokens[i - 1].kind == Kind::Digit) {
        --i;
    }
    bool hasWhole = false;
    while (i > 0) {
        hasWhole = tokens[--i].kind == Kind::Digit || hasWhole;
    }
    double whole = hasWhole ? std::floor(value) : 0;
    const double rest = value - whole;
    const int fixedBottom = std::min(fixed.trimmed().toInt(), 9999);
    static constexpr std::array most{9, 9, 99, 999};
    double top = std::round(rest);
    int bottom = 1;
    if (fixedBottom > 0) {
        bottom = fixedBottom;
        top = std::round(rest * bottom);
    } else {
        for (int candidate = 2; candidate <= most[std::min(places, most.size() - 1)]; ++candidate) {
            const double nearest = std::round(rest * candidate);
            if (std::abs(rest - nearest / candidate) < std::abs(rest - top / bottom) - 1e-12) {
                top = nearest;
                bottom = candidate;
            }
        }
    }
    if (hasWhole && top == bottom) {
        whole += 1;
        top = 0;
    }
    const QString fraction = QString::number(top, 'f', 0) + u'/' + QString::number(bottom);
    if (!hasWhole) {
        return fraction;
    }
    const QString before = QString::number(whole, 'f', 0);
    return top == 0 ? before : whole == 0 ? fraction : before + u' ' + fraction;
}

struct Moment
{
    int year = 1900;
    int month = 1;
    int day = 0;
    int weekDay = 6; // 1: Monday
    qint64 seconds = 0; // of the day
    int milliseconds = 0;
    double all = 0; // seconds since the beginning
};

Moment momentOf(double value, bool startsIn1904, bool withMilliseconds)
{
    Moment moment;
    const double step = withMilliseconds ? 1000 : 1;
    moment.all = std::round(value * secondsOfDay * step) / step;
    const double day = std::floor(moment.all / secondsOfDay);
    const double ofDay = moment.all - day * secondsOfDay;
    moment.seconds = qint64(std::floor(ofDay));
    moment.milliseconds = std::min(999, int(std::round((ofDay - double(moment.seconds)) * 1000)));
    if (!startsIn1904 && day == 60) {
        // Spreadsheets that start in 1900 have a 29 February that was never there.
        moment.month = 2;
        moment.day = 29;
        moment.weekDay = 3;
        return moment;
    }
    if (!startsIn1904 && day == 0) {
        return moment;
    }
    const QDate first = startsIn1904 ? QDate(1904, 1, 1) : day < 60 ? QDate(1899, 12, 31) : QDate(1899, 12, 30);
    const QDate date = first.addDays(qint64(day));
    moment.year = date.year();
    moment.month = date.month();
    moment.day = date.day();
    moment.weekDay = date.dayOfWeek();
    return moment;
}

QString padded(qint64 number, qsizetype width)
{
    return QString::number(number).rightJustified(width, u'0');
}

QString datePart(const QString& code, const Moment& moment, bool isMinutes, bool twelveHours)
{
    const QLocale locale;
    const qsizetype length = code.size();
    const QChar letter = code.front();
    const auto nameLength = length == 3 ? QLocale::ShortFormat : QLocale::LongFormat;
    if (letter == u'y') {
        return length > 2 ? padded(moment.year, 4) : padded(moment.year % 100, 2);
    }
    if (letter == u'd') {
        return length <= 2 ? padded(moment.day, length) : locale.dayName(moment.weekDay, nameLength);
    }
    if (letter == u'h') {
        const qint64 hours = moment.seconds / 3600;
        return padded(twelveHours ? (hours + 11) % 12 + 1 : hours, std::min<qsizetype>(length, 2));
    }
    if (letter == u's') {
        return padded(moment.seconds % 60, std::min<qsizetype>(length, 2));
    }
    if (length <= 2) {
        return padded(isMinutes ? moment.seconds / 60 % 60 : moment.month, length);
    }
    return length == 5 ? locale.monthName(moment.month).left(1) : locale.monthName(moment.month, nameLength);
}

QString dateAndTime(const Tokens& tokens, double value, bool startsIn1904, const TableValueReader& region)
{
    const auto isPart = [&tokens](size_t i) {
        return tokens[i].kind == Kind::Date || tokens[i].kind == Kind::Elapsed;
    };
    // An "m" is minutes after hours and before seconds.
    const auto isBeforeSeconds = [&](size_t i) {
        for (++i; i < tokens.size(); ++i) {
            if (isPart(i)) {
                return tokens[i].text.startsWith(u's');
            }
        }
        return false;
    };
    bool twelveHours = false;
    bool hasMilliseconds = false;
    for (size_t i = 0; i < tokens.size(); ++i) {
        twelveHours = twelveHours || tokens[i].kind == Kind::AmPm;
        hasMilliseconds = hasMilliseconds || (tokens[i].kind == Kind::Digit && i > 0);
    }
    const Moment moment = momentOf(value, startsIn1904, hasMilliseconds);
    QString result;
    bool afterHours = false;
    for (size_t i = 0; i < tokens.size(); ++i) {
        const SpreadsheetFormatToken& token = tokens[i];
        if (token.kind == Kind::Date) {
            result += datePart(token.text, moment, afterHours || isBeforeSeconds(i), twelveHours);
        } else if (token.kind == Kind::Elapsed) {
            const double unit = token.text.startsWith(u'h') ? 3600 : token.text.startsWith(u'm') ? 60 : 1;
            result += padded(qint64(std::floor(moment.all / unit)), token.text.size());
        } else if (token.kind == Kind::AmPm) {
            result += (moment.seconds >= 12 * 3600 ? QStringLiteral("PM") : QStringLiteral("AM"))
                          .left(token.text.size() > 3 ? 2 : 1);
        } else if (token.kind == Kind::Point && i + 1 < tokens.size() && tokens[i + 1].kind == Kind::Digit) {
            QString parts = padded(moment.milliseconds, 3);
            result += region.decimalSeparator();
            for (; i + 1 < tokens.size() && tokens[i + 1].kind == Kind::Digit; ++i) {
                result += parts.left(1);
                parts.remove(0, 1);
            }
        } else {
            result += token.text;
        }
        if (isPart(i)) {
            afterHours = token.text.startsWith(u'h');
        }
    }
    return result;
}

QString withSection(const SpreadsheetFormatSection& section, double value, bool startsIn1904,
                    const TableValueReader& region)
{
    if (section.isDate()) {
        return value >= 0 && value < firstDayAfter9999 ? dateAndTime(section.tokens, value, startsIn1904, region)
                                                       : generalNumber(value, region);
    }
    if (section.has(Kind::Digit)) {
        return section.has(Kind::Fraction) ? numberAsFraction(section.tokens, value)
                                           : plainNumber(section.tokens, value, region);
    }
    QString result;
    for (const SpreadsheetFormatToken& token : section.tokens) {
        result += token.kind == Kind::General || token.kind == Kind::Text ? generalNumber(value, region) : token.text;
    }
    return result;
}

} // namespace

QString builtInNumberFormat(int number, const TableValueReader& region)
{
    using Order = TableFormatSettings::DateOrder;
    if (number == 14 || number == 22 || (number >= 27 && number <= 31) || number == 36
        || (number >= 50 && number <= 58)) {
        QString separator = region.dateSeparator();
        separator = u'"' + separator.remove(u'"') + u'"';
        const QStringList parts = region.dateOrder() == Order::YearMonthDay ? QStringList{"yyyy", "mm", "dd"}
            : region.dateOrder() == Order::DayMonthYear                     ? QStringList{"dd", "mm", "yyyy"}
                                                                            : QStringList{"m", "d", "yyyy"};
        return parts.join(separator) + (number == 22 ? QStringLiteral(" h:mm") : QString());
    }
    struct Known
    {
        int number;
        const char* format;
    };
    static constexpr std::array known{
        Known{0, "General"},
        Known{1, "0"},
        Known{2, "0.00"},
        Known{3, "#,##0"},
        Known{4, "#,##0.00"},
        Known{5, "\"$\"#,##0;(\"$\"#,##0)"},
        Known{6, "\"$\"#,##0;(\"$\"#,##0)"},
        Known{7, "\"$\"#,##0.00;(\"$\"#,##0.00)"},
        Known{8, "\"$\"#,##0.00;(\"$\"#,##0.00)"},
        Known{9, "0%"},
        Known{10, "0.00%"},
        Known{11, "0.00E+00"},
        Known{12, "# ?/?"},
        Known{13, "# ##/##"},
        Known{15, "d-mmm-yy"},
        Known{16, "d-mmm"},
        Known{17, "mmm-yy"},
        Known{18, "h:mm AM/PM"},
        Known{19, "h:mm:ss AM/PM"},
        Known{20, "h:mm"},
        Known{21, "h:mm:ss"},
        Known{37, "#,##0;(#,##0)"},
        Known{38, "#,##0;(#,##0)"},
        Known{39, "#,##0.00;(#,##0.00)"},
        Known{40, "#,##0.00;(#,##0.00)"},
        Known{41, "#,##0;(#,##0);\"-\""},
        Known{42, "\"$\"#,##0;\"$\"(#,##0);\"$\"\"-\""},
        Known{43, "#,##0.00;(#,##0.00);\"-\""},
        Known{44, "\"$\"#,##0.00;\"$\"(#,##0.00);\"$\"\"-\""},
        Known{45, "mm:ss"},
        Known{46, "[h]:mm:ss"},
        Known{47, "mm:ss.0"},
        Known{48, "##0.0E+0"},
        Known{49, "@"}};
    const auto found = std::ranges::find(known, number, &Known::number);
    return found == known.end() ? QString() : QString::fromLatin1(found->format);
}

QString spreadsheetNumber(double value, const QString& format, bool startsIn1904, const TableValueReader& region)
{
    if (!std::isfinite(value)) {
        return QString::number(value);
    }
    if (format.isEmpty() || format == u"General" || format == u"@" || format.size() > longestFormat) {
        return generalNumber(value, region);
    }
    std::vector<SpreadsheetFormatSection> sections = spreadsheetFormatSections(format);
    sections.resize(std::min<size_t>(sections.size(), 3)); // the fourth one is for texts
    bool showsSign = value < 0;
    const SpreadsheetFormatSection* section = nullptr;
    if (std::ranges::any_of(sections, &SpreadsheetFormatSection::hasCondition)) {
        for (const SpreadsheetFormatSection& one : sections) {
            if (one.accepts(value)) {
                section = &one;
                showsSign = showsSign && !one.comparison.startsWith(QLatin1Char('<'));
                break;
            }
        }
        if (!section) {
            return generalNumber(value, region);
        }
    } else if (value < 0 && sections.size() > 1) {
        section = &sections[1];
        showsSign = false;
    } else {
        section = value == 0 && sections.size() > 2 ? &sections[2] : &sections[0];
    }
    if (section->isDate() && value < 0) {
        return generalNumber(value, region);
    }
    const QString text = withSection(*section, std::abs(value), startsIn1904, region).trimmed();
    return showsSign && !text.isEmpty() ? u'-' + text : text;
}

std::optional<double> spreadsheetDateNumber(const QString& isoDate, bool startsIn1904)
{
    if (const QTime time = QTime::fromString(isoDate, Qt::ISODateWithMs); time.isValid()) {
        return time.msecsSinceStartOfDay() / (secondsOfDay * 1000);
    }
    const QDateTime moment = QDateTime::fromString(isoDate, Qt::ISODateWithMs);
    if (!moment.isValid()) {
        return std::nullopt;
    }
    const QDate first = startsIn1904 ? QDate(1904, 1, 1) : QDate(1899, 12, 30);
    return double(first.daysTo(moment.date())) + moment.time().msecsSinceStartOfDay() / (secondsOfDay * 1000);
}

} // namespace chrono_compare
