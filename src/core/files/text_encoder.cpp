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

#include "files/text_encoder.h"

#include "files/text_encoding.h"

#include <QtEndian>

#include <array>
#include <cerrno>

// --- Version ------------------------------------------------------------
// text_encoder.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr const char* hostUtf16 = Q_BYTE_ORDER == Q_LITTLE_ENDIAN ? "UTF-16LE" : "UTF-16BE";
constexpr char16_t questionMark = u'?';

} // namespace

TextEncoder::TextEncoder(const QString& encodingName, bool writeKeptBytes)
    : m_converter(::iconv_open(normalizedEncodingName(encodingName).toLatin1().constData(), hostUtf16))
    , m_writeKeptBytes(writeKeptBytes)
{
}

TextEncoder::~TextEncoder()
{
    if (valid())
        ::iconv_close(m_converter);
}

bool TextEncoder::valid() const
{
    return m_converter != reinterpret_cast<iconv_t>(-1);
}

void TextEncoder::convert(const char16_t* units, qsizetype count, qsizetype start, QByteArray& bytes,
                          const Unrepresentable& unrepresentable)
{
    // iconv does not change its input, its signature only fails to say so.
    char* input = const_cast<char*>(reinterpret_cast<const char*>(units));
    size_t inputLeft = size_t(count) * sizeof(char16_t);
    std::array<char, 4 * 1024> buffer;
    while (inputLeft > 0) {
        char* output = buffer.data();
        size_t outputLeft = buffer.size();
        const size_t result = ::iconv(m_converter, &input, &inputLeft, &output, &outputLeft);
        const int failure = result == size_t(-1) ? errno : 0;
        bytes.append(buffer.data(), qsizetype(buffer.size() - outputLeft));
        if (inputLeft == 0 || failure == 0 || failure == E2BIG)
            continue;
        const qsizetype position = reinterpret_cast<const char16_t*>(input) - units;
        const bool isPair = position + 1 < count && QChar::isHighSurrogate(units[position])
            && QChar::isLowSurrogate(units[position + 1]);
        const qsizetype length = isPair ? 2 : 1;
        unrepresentable(start + position,
                        isPair ? QChar::surrogateToUcs4(units[position], units[position + 1])
                               : char32_t(units[position]));
        input += length * qsizetype(sizeof(char16_t));
        inputLeft -= size_t(length) * sizeof(char16_t);
        if (units != &questionMark)
            convert(&questionMark, 1, start, bytes, [](qsizetype, char32_t) {});
    }
}

QByteArray TextEncoder::encode(const QString& text, const Unrepresentable& unrepresentable)
{
    QByteArray bytes;
    if (!valid())
        return bytes;
    const char16_t* units = reinterpret_cast<const char16_t*>(text.utf16());
    qsizetype start = 0;
    for (qsizetype position = 0; m_writeKeptBytes && position < text.size(); ++position) {
        if (QChar::isHighSurrogate(units[position]) && position + 1 < text.size()
            && QChar::isLowSurrogate(units[position + 1])) {
            ++position;
        } else if (isKeptByte(units[position])) {
            convert(units + start, position - start, start, bytes, unrepresentable);
            bytes.append(char(units[position] - 0xDC00));
            start = position + 1;
        }
    }
    convert(units + start, text.size() - start, start, bytes, unrepresentable);
    return bytes;
}

QByteArray TextEncoder::finish()
{
    std::array<char, 64> buffer;
    char* output = buffer.data();
    size_t outputLeft = buffer.size();
    if (valid())
        ::iconv(m_converter, nullptr, nullptr, &output, &outputLeft);
    return QByteArray(buffer.data(), qsizetype(buffer.size() - outputLeft));
}

} // namespace chrono_compare
