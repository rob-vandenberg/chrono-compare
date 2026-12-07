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

#include "files/text_decoder.h"

#include "files/text_encoding.h"

#include <QtEndian>

#include <array>
#include <cerrno>

// --- Version ------------------------------------------------------------
// text_decoder.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr const char* hostUtf16 = Q_BYTE_ORDER == Q_LITTLE_ENDIAN ? "UTF-16LE" : "UTF-16BE";

} // namespace

TextDecoder::TextDecoder(const QString& encodingName)
    : m_converter(::iconv_open(hostUtf16, normalizedEncodingName(encodingName).toLatin1().constData()))
{
}

TextDecoder::~TextDecoder()
{
    if (valid())
        ::iconv_close(m_converter);
}

bool TextDecoder::valid() const
{
    return m_converter != reinterpret_cast<iconv_t>(-1);
}

QString TextDecoder::decode(const QByteArray& bytes, bool isLast)
{
    QString text;
    if (!valid())
        return text;
    QByteArray joined = m_pending + bytes;
    m_pending.clear();
    char* input = joined.data();
    size_t inputLeft = size_t(joined.size());
    std::array<char16_t, 16 * 1024> units;

    const auto convert = [&](bool flush) {
        char* output = reinterpret_cast<char*>(units.data());
        size_t outputLeft = sizeof(units);
        const size_t result = flush ? ::iconv(m_converter, nullptr, nullptr, &output, &outputLeft)
                                    : ::iconv(m_converter, &input, &inputLeft, &output, &outputLeft);
        const int failure = result == size_t(-1) ? errno : 0;
        text.append(reinterpret_cast<const QChar*>(units.data()),
                    qsizetype((sizeof(units) - outputLeft) / sizeof(char16_t)));
        return failure;
    };

    while (inputLeft > 0) {
        const int failure = convert(false);
        if (inputLeft == 0 || failure == 0 || failure == E2BIG)
            continue;
        if (failure == EINVAL && !isLast) {
            m_pending = QByteArray(input, qsizetype(inputLeft));
            return text;
        }
        text.append(QChar(char16_t(0xDC00 + static_cast<unsigned char>(*input))));
        ++input;
        --inputLeft;
        ++m_keptByteCount;
    }
    if (isLast)
        convert(true); // some encodings hold the last character back
    return text;
}

} // namespace chrono_compare
