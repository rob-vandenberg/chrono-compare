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

#include "files/text_encoding.h"

#include <array>
#include <iconv.h>
#include <langinfo.h>
#include <locale.h>

// --- Version ------------------------------------------------------------
// text_encoding.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr std::array usualNames{
    "UTF-8",        "UTF-16LE",     "UTF-16BE",     "UTF-32LE",     "UTF-32BE",     "UTF-7",
    "US-ASCII",     "WINDOWS-1250", "WINDOWS-1251", "WINDOWS-1252", "WINDOWS-1253", "WINDOWS-1254",
    "WINDOWS-1255", "WINDOWS-1256", "WINDOWS-1257", "WINDOWS-1258", "ISO-8859-1",   "ISO-8859-2",
    "ISO-8859-3",   "ISO-8859-4",   "ISO-8859-5",   "ISO-8859-6",   "ISO-8859-7",   "ISO-8859-8",
    "ISO-8859-9",   "ISO-8859-10",  "ISO-8859-11",  "ISO-8859-13",  "ISO-8859-14",  "ISO-8859-15",
    "ISO-8859-16",  "IBM437",       "IBM737",       "IBM775",       "IBM850",       "IBM852",
    "IBM855",       "IBM857",       "IBM858",       "IBM860",       "IBM861",       "IBM862",
    "IBM863",       "IBM864",       "IBM865",       "IBM866",       "IBM869",       "WINDOWS-874",
    "KOI8-R",       "KOI8-U",       "TIS-620",      "MACINTOSH",    "MAC-CYRILLIC", "SHIFT_JIS",
    "WINDOWS-31J",  "EUC-JP",       "ISO-2022-JP",  "GB2312",       "GBK",          "GB18030",
    "BIG5",         "BIG5-HKSCS",   "EUC-TW",       "EUC-KR",       "UHC",          "JOHAB",
    "ISO-2022-KR",  "VISCII",       "TCVN",         "IBM037",       "IBM500",       "IBM1047",
};

} // namespace

QString normalizedEncodingName(const QString& name)
{
    const QString plain = name.section(QLatin1Char('/'), 0, 0).trimmed().toUpper();
    if (plain == QLatin1String("UTF8"))
        return QStringLiteral("UTF-8");
    // iconv would add and remove a byte order mark of its own for these.
    if (plain == QLatin1String("UTF-16") || plain == QLatin1String("UTF16") || plain == QLatin1String("UCS-2")
        || plain == QLatin1String("UCS2") || plain == QLatin1String("UNICODE"))
        return QStringLiteral("UTF-16LE");
    if (plain == QLatin1String("UTF-32") || plain == QLatin1String("UTF32"))
        return QStringLiteral("UTF-32LE");
    return plain;
}

bool isKnownEncoding(const QString& name)
{
    const QByteArray plain = normalizedEncodingName(name).toLatin1();
    if (plain.isEmpty())
        return false;
    for (const bool reading : {true, false}) {
        const iconv_t converter = reading ? ::iconv_open("UTF-16LE", plain.constData())
                                          : ::iconv_open(plain.constData(), "UTF-16LE");
        if (converter == reinterpret_cast<iconv_t>(-1))
            return false;
        ::iconv_close(converter);
    }
    return true;
}

QStringList usualEncodings()
{
    QStringList known;
    for (const char* name : usualNames) {
        if (isKnownEncoding(QLatin1String(name)))
            known.append(QLatin1String(name));
    }
    return known;
}

QByteArray byteOrderMarkOf(const QString& encodingName)
{
    const QString name = normalizedEncodingName(encodingName);
    if (name == QLatin1String("UTF-8"))
        return QByteArrayLiteral("\xEF\xBB\xBF");
    if (name == QLatin1String("UTF-16LE"))
        return QByteArrayLiteral("\xFF\xFE");
    if (name == QLatin1String("UTF-16BE"))
        return QByteArrayLiteral("\xFE\xFF");
    if (name == QLatin1String("UTF-32LE"))
        return QByteArray("\xFF\xFE\0\0", 4);
    if (name == QLatin1String("UTF-32BE"))
        return QByteArray("\0\0\xFE\xFF", 4);
    return {};
}

QString systemFallbackEncoding()
{
    QString name;
    // Asked of a fresh locale: Qt sets the program's own to UTF-8.
    if (const locale_t locale = ::newlocale(LC_CTYPE_MASK, "", nullptr)) {
        name = normalizedEncodingName(QString::fromLatin1(::nl_langinfo_l(CODESET, locale)));
        ::freelocale(locale);
    }
    if (name.isEmpty() || name == QLatin1String("UTF-8") || name == QLatin1String("ANSI_X3.4-1968")
        || !isKnownEncoding(name))
        return QStringLiteral("WINDOWS-1252");
    return name;
}

} // namespace chrono_compare
