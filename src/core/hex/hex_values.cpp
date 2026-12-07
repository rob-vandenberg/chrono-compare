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

#include "hex/hex_values.h"

#include <QLocale>
#include <QtEndian>

#include <bit>

// --- Version ------------------------------------------------------------
// hex_values.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

template <typename Number>
Number numberOf(const QByteArray& bytes, bool littleEndian)
{
    return littleEndian ? qFromLittleEndian<Number>(bytes.constData()) : qFromBigEndian<Number>(bytes.constData());
}

// Like 4.54146877534119E24.
QString floatingText(double number)
{
    QLocale locale;
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    return locale.toString(number, 'G', 15).replace(QLatin1String("E+"), QLatin1String("E"));
}

} // namespace

QString hexValueText(HexValue value, const QByteArray& bytes, bool littleEndian)
{
    static constexpr qsizetype lengths[] = {1, 2, 4, 4, 8};
    if (bytes.size() < lengths[int(value)]) {
        return {};
    }
    switch (value) {
    case HexValue::Byte:
        return QString::number(quint8(bytes.at(0)));
    case HexValue::TwoBytes:
        return QString::number(numberOf<quint16>(bytes, littleEndian));
    case HexValue::FourBytes:
        return QString::number(numberOf<quint32>(bytes, littleEndian));
    case HexValue::FloatingSingle:
        return floatingText(double(std::bit_cast<float>(numberOf<quint32>(bytes, littleEndian))));
    case HexValue::FloatingDouble:
        return floatingText(std::bit_cast<double>(numberOf<quint64>(bytes, littleEndian)));
    }
    return {};
}

QString hexAddress(qint64 offset, int digits)
{
    return QStringLiteral("%1").arg(offset, digits, 16, QLatin1Char('0')).toUpper();
}

} // namespace chrono_compare
