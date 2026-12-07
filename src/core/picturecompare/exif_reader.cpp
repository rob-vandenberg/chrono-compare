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

#include "picturecompare/exif_reader.h"

#include "picturecompare/exif_tags.h"

#include <QCoreApplication>
#include <QLocale>
#include <QStringList>
#include <QtEndian>

#include <algorithm>
#include <bit>
#include <cmath>
#include <optional>
#include <vector>

// --- Version ------------------------------------------------------------
// exif_reader.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr quint32 mostValues = 16; // of one entry
constexpr qint64 longestText = 4096;
constexpr int mostEntries = 1000;

constexpr quint16 exifOffsetTag = 0x8769;
constexpr quint16 gpsOffsetTag = 0x8825;

// The numbers of the data, in the order its first bytes tell.
class ExifBytes
{
public:
    explicit ExifBytes(QByteArrayView data)
        : m_data(data)
        , m_isBig(data.startsWith("MM"))
    {
    }

    qint64 size() const { return m_data.size(); }
    bool has(qint64 at, qint64 length) const { return at >= 0 && length >= 0 && at <= size() && length <= size() - at; }
    QByteArrayView bytes(qint64 at, qint64 length) const { return m_data.sliced(at, length); }
    // Only where has() says so.
    quint16 two(qint64 at) const { return number<quint16>(at); }
    quint32 four(qint64 at) const { return number<quint32>(at); }
    quint64 eight(qint64 at) const { return number<quint64>(at); }

private:
    template <typename Number>
    Number number(qint64 at) const
    {
        const char* from = m_data.data() + at;
        return m_isBig ? qFromBigEndian<Number>(from) : qFromLittleEndian<Number>(from);
    }

    QByteArrayView m_data;
    bool m_isBig;
};

enum ExifType : quint16 {
    Byte = 1,
    Ascii = 2,
    Short = 3,
    Long = 4,
    Rational = 5,
    SignedByte = 6,
    Undefined = 7,
    SignedShort = 8,
    SignedLong = 9,
    SignedRational = 10,
    Float = 11,
    Double = 12,
};

int sizeOf(quint16 type)
{
    switch (type) {
    case Byte:
    case Ascii:
    case SignedByte:
    case Undefined:
        return 1;
    case Short:
    case SignedShort:
        return 2;
    case Long:
    case SignedLong:
    case Float:
        return 4;
    case Rational:
    case SignedRational:
    case Double:
        return 8;
    default:
        return 0;
    }
}

struct ExifValue
{
    quint16 type = 0;
    quint32 count = 0;
    QByteArrayView bytes{};
    std::vector<double> numbers{}; // the first ones
    // Of a first value that is a rational number.
    qint64 numerator = 0;
    qint64 denominator = 1;
};

double numberAt(const ExifBytes& data, quint16 type, qint64 at)
{
    const auto quotient = [](double upper, double lower) { return lower == 0 ? 0 : upper / lower; };
    switch (type) {
    case Short:
        return data.two(at);
    case Long:
        return data.four(at);
    case Rational:
        return quotient(data.four(at), data.four(at + 4));
    case SignedByte:
        return qint8(data.bytes(at, 1).front());
    case SignedShort:
        return qint16(data.two(at));
    case SignedLong:
        return qint32(data.four(at));
    case SignedRational:
        return quotient(qint32(data.four(at)), qint32(data.four(at + 4)));
    case Float:
        return std::bit_cast<float>(data.four(at));
    case Double:
        return std::bit_cast<double>(data.eight(at));
    default:
        return quint8(data.bytes(at, 1).front());
    }
}

std::optional<ExifValue> valueAt(const ExifBytes& data, qint64 entry)
{
    ExifValue value;
    value.type = data.two(entry + 2);
    value.count = data.four(entry + 4);
    const int size = sizeOf(value.type);
    const qint64 length = qint64(size) * value.count;
    const qint64 at = length <= 4 ? entry + 8 : data.four(entry + 8);
    if (size == 0 || value.count == 0 || !data.has(at, length)) {
        return std::nullopt;
    }
    value.bytes = data.bytes(at, length);
    if (value.type != Ascii) {
        for (quint32 i = 0; i < std::min(value.count, mostValues); ++i) {
            value.numbers.push_back(numberAt(data, value.type, at + qint64(size) * i));
        }
    }
    if (value.type == Rational) {
        value.numerator = data.four(at);
        value.denominator = data.four(at + 4);
    } else if (value.type == SignedRational) {
        value.numerator = qint32(data.four(at));
        value.denominator = qint32(data.four(at + 4));
    }
    return value;
}

QString numberText(double number)
{
    return QLocale::c().toString(number, 'g', 8);
}

QString textOf(QByteArrayView bytes)
{
    const qsizetype end = bytes.indexOf('\0');
    const QByteArrayView text = end < 0 ? bytes : bytes.first(end);
    return QString::fromUtf8(text.first(std::min<qsizetype>(text.size(), longestText))).trimmed();
}

QString hexText(QByteArrayView bytes)
{
    QString text = QString::fromLatin1(bytes.first(std::min<qsizetype>(bytes.size(), 64)).toByteArray().toHex(' '));
    return bytes.size() > 64 ? text + QStringLiteral(" ...") : text;
}

QString plainText(const ExifValue& value)
{
    if (value.type == Ascii) {
        return textOf(value.bytes);
    }
    if (value.type == Undefined) {
        return hexText(value.bytes);
    }
    QStringList texts;
    for (const double number : value.numbers) {
        texts.append(numberText(number));
    }
    if (value.count > value.numbers.size()) {
        texts.append(QStringLiteral("..."));
    }
    return texts.join(QStringLiteral(", "));
}

QString exposureText(const ExifValue& value)
{
    if (value.numerator > 0 && value.denominator > value.numerator) {
        return QStringLiteral("1/%1\"").arg(
            QString::number(std::llround(double(value.denominator) / double(value.numerator))));
    }
    return plainText(value) + QLatin1Char('"');
}

// "2012:09:07 13:55:59"
QString dateText(const QString& text)
{
    if (text.size() >= 10 && text.at(4) == QLatin1Char(':') && text.at(7) == QLatin1Char(':')) {
        QString date = text;
        return date.replace(4, 1, QLatin1Char('-')).replace(7, 1, QLatin1Char('-'));
    }
    return text;
}

// The first 8 bytes of a comment name how its letters are written.
QString commentText(const ExifValue& value)
{
    if (value.bytes.startsWith("ASCII")) {
        return textOf(value.bytes.sliced(std::min<qsizetype>(8, value.bytes.size())));
    }
    return hexText(value.bytes);
}

QString valueText(const ExifTag& tag, const ExifValue& value)
{
    switch (tag.meaning) {
    case ExifMeaning::Plain:
        break;
    case ExifMeaning::Date:
        return dateText(plainText(value));
    case ExifMeaning::ExposureTime:
        return exposureText(value);
    case ExifMeaning::FNumber:
        return QStringLiteral("f/%1").arg(plainText(value));
    case ExifMeaning::Millimeters:
        return QCoreApplication::translate("PictureMetadata", "%1 mm").arg(plainText(value));
    case ExifMeaning::Comment:
        return commentText(value);
    case ExifMeaning::Version:
        return QString::fromLatin1(value.bytes.first(std::min<qsizetype>(value.bytes.size(), 8)));
    case ExifMeaning::Named:
        if (!value.numbers.empty()) {
            const QString name = exifValueName(tag.number, qint64(value.numbers.front()));
            return name.isEmpty() ? plainText(value) : name;
        }
        break;
    }
    return plainText(value);
}

// One directory of the data, and where the two that hang on it stand.
struct Directories
{
    qint64 exif = -1;
    qint64 gps = -1;
};

Directories readDirectory(const ExifBytes& data, qint64 at, ExifGroup group, QList<PictureMetadataEntry>& entries)
{
    Directories others;
    if (at < 0 || !data.has(at, 2)) {
        return others;
    }
    const int count = data.two(at);
    for (int i = 0; i < count && entries.size() < mostEntries; ++i) {
        const qint64 entry = at + 2 + qint64(i) * 12;
        if (!data.has(entry, 12)) {
            return others;
        }
        const ExifTag* tag = findExifTag(group, data.two(entry));
        const std::optional<ExifValue> value = valueAt(data, entry);
        if (tag == nullptr || !value) {
            continue;
        }
        if (group == ExifGroup::Image && !value->numbers.empty()) {
            if (tag->number == exifOffsetTag) {
                others.exif = qint64(value->numbers.front());
            } else if (tag->number == gpsOffsetTag) {
                others.gps = qint64(value->numbers.front());
            }
        }
        entries.append({exifGroupName(group), exifTagName(*tag), valueText(*tag, *value)});
    }
    return others;
}

} // namespace

QList<PictureMetadataEntry> readExif(QByteArrayView data)
{
    QList<PictureMetadataEntry> entries;
    const ExifBytes bytes(data);
    if (!bytes.has(0, 8) || !(data.startsWith("II") || data.startsWith("MM")) || bytes.two(2) != 42) {
        return entries;
    }
    const Directories others = readDirectory(bytes, bytes.four(4), ExifGroup::Image, entries);
    readDirectory(bytes, others.exif, ExifGroup::Camera, entries);
    readDirectory(bytes, others.gps, ExifGroup::Gps, entries);
    return entries;
}

} // namespace chrono_compare
