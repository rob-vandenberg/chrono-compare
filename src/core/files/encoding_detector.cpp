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

#include "files/encoding_detector.h"

#include <QChar>

#include <algorithm>

// --- Version ------------------------------------------------------------
// encoding_detector.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr qsizetype sampleSize = 64 * 1024;

// How many plain letters, spaces and line ends the sample has as UTF-16 of
// this byte order; -1 when it cannot be such a text.
int scoreAsUtf16(const QByteArray& sample, bool littleEndian)
{
    int score = 0;
    const auto unitAt = [&](qsizetype index) {
        const int first = static_cast<unsigned char>(sample[index]);
        const int second = static_cast<unsigned char>(sample[index + 1]);
        return char16_t(littleEndian ? first | (second << 8) : (first << 8) | second);
    };
    for (qsizetype index = 0; index + 1 < sample.size(); index += 2) {
        const char16_t unit = unitAt(index);
        if (unit == u'\t' || unit == u'\n' || unit == u'\r' || (unit >= 0x20 && unit < 0x7F)) {
            ++score;
            continue;
        }
        if (QChar::isHighSurrogate(unit)) {
            const bool cutOff = index + 3 >= sample.size();
            if (!cutOff && !QChar::isLowSurrogate(unitAt(index + 2)))
                return -1;
            index += 2;
            continue;
        }
        const QChar::Category category = QChar::category(unit);
        if (category == QChar::Other_NotAssigned || category == QChar::Other_Surrogate
            || category == QChar::Other_PrivateUse || (category == QChar::Other_Control && unit != u'\f'))
            return -1;
    }
    return score;
}

} // namespace

void EncodingDetector::followUtf8(unsigned char byte)
{
    if (m_continuationsLeft > 0) {
        const bool continues = byte >= m_lowestNext && byte <= m_highestNext;
        m_lowestNext = 0x80;
        m_highestNext = 0xBF;
        if (continues) {
            if (--m_continuationsLeft == 0)
                ++m_goodSequences;
            return;
        }
        m_continuationsLeft = 0;
        ++m_badSequences;
    }
    if (byte < 0x80)
        return;
    // The second byte's limits leave out overlong forms, surrogates and what lies above U+10FFFF.
    if (byte >= 0xC2 && byte <= 0xDF) {
        m_continuationsLeft = 1;
    } else if (byte >= 0xE0 && byte <= 0xEF) {
        m_continuationsLeft = 2;
        if (byte == 0xE0)
            m_lowestNext = 0xA0;
        else if (byte == 0xED)
            m_highestNext = 0x9F;
    } else if (byte >= 0xF0 && byte <= 0xF4) {
        m_continuationsLeft = 3;
        if (byte == 0xF0)
            m_lowestNext = 0x90;
        else if (byte == 0xF4)
            m_highestNext = 0x8F;
    } else {
        ++m_badSequences;
    }
}

void EncodingDetector::feed(const QByteArray& bytes)
{
    if (m_sample.size() < sampleSize)
        m_sample.append(bytes.first(std::min(bytes.size(), sampleSize - m_sample.size())));
    for (const char byte : bytes)
        followUtf8(static_cast<unsigned char>(byte));
}

EncodingDetector::Result EncodingDetector::result(const QString& fallbackEncoding) const
{
    // The marks; UTF-32LE first, because its mark begins with that of UTF-16LE.
    for (const char* name : {"UTF-8", "UTF-32LE", "UTF-32BE", "UTF-16LE", "UTF-16BE"}) {
        if (m_sample.startsWith(byteOrderMarkOf(QLatin1String(name))))
            return {{QLatin1String(name), true}, false};
    }

    const bool hasNull = m_sample.contains('\0');
    if (hasNull) {
        const int little = scoreAsUtf16(m_sample, true);
        const int big = scoreAsUtf16(m_sample, false);
        if (little > 0 && little > big)
            return {{QStringLiteral("UTF-16LE"), false}, false};
        if (big > 0 && big > little)
            return {{QStringLiteral("UTF-16BE"), false}, false};
    }

    // A few damaged bytes do not make a long UTF-8 text something else.
    const qint64 bad = m_badSequences + (m_continuationsLeft > 0 ? 1 : 0);
    const bool isUtf8 = bad == 0 || (!hasNull && m_goodSequences >= 20 * bad);
    return {{isUtf8 ? QStringLiteral("UTF-8") : normalizedEncodingName(fallbackEncoding), false}, hasNull};
}

} // namespace chrono_compare
