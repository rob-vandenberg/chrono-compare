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

#include "hex/hex_search.h"

#include <QStringEncoder>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_search.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 chunkSize = 1024 * 1024;

void foldCase(QByteArray& bytes)
{
    for (char& byte : bytes) {
        byte = byte >= 'A' && byte <= 'Z' ? char(byte + 'a' - 'A') : byte;
    }
}

// Calls found(offset) for the matches of a stretch, in ascending order, until it answers false.
template <typename Found>
bool searchStretch(const HexContent& content, const HexPattern& pattern, qint64 start, qint64 end, const Found& found)
{
    QByteArray bytes(end - start, Qt::Uninitialized);
    if (!content.read(start, bytes.data(), bytes.size())) {
        return false;
    }
    if (pattern.ignoreCase) {
        foldCase(bytes);
    }
    for (qsizetype at = bytes.indexOf(pattern.bytes); at >= 0; at = bytes.indexOf(pattern.bytes, at + 1)) {
        if (!found(start + at)) {
            break;
        }
    }
    return true;
}

HexPattern folded(HexPattern pattern)
{
    if (pattern.ignoreCase) {
        foldCase(pattern.bytes);
    }
    return pattern;
}

} // namespace

std::optional<QByteArray> bytesOfHex(const QString& text)
{
    QByteArray digits;
    for (const QChar character : text) {
        if (character.isSpace()) {
            continue;
        }
        const char digit = character.toLatin1();
        const bool isDigit = (digit >= '0' && digit <= '9') || (digit >= 'a' && digit <= 'f')
            || (digit >= 'A' && digit <= 'F');
        if (!isDigit) {
            return std::nullopt;
        }
        digits.append(digit);
    }
    if (digits.isEmpty() || digits.size() % 2 != 0) {
        return std::nullopt;
    }
    return QByteArray::fromHex(digits);
}

std::optional<QByteArray> searchBytes(const QString& text, HexSearchKind kind)
{
    if (kind == HexSearchKind::Bytes) {
        return bytesOfHex(text);
    }
    if (text.isEmpty()) {
        return std::nullopt;
    }
    if (kind == HexSearchKind::Text) {
        return text.toUtf8();
    }
    QStringEncoder encoder(QStringEncoder::Utf16LE);
    return QByteArray(encoder.encode(text));
}

HexSearchResult findHex(const HexContent& content, const HexPattern& wanted, qint64 offset, bool forward,
                        const HexSearchStop& isCancelled)
{
    const HexPattern pattern = folded(wanted);
    HexSearchResult result;
    const qint64 length = pattern.bytes.size();
    const qint64 lastStart = content.size() - length; // of a match
    if (length == 0 || lastStart < 0) {
        return result;
    }
    const auto keep = [&](qint64 match) {
        result.matches = {match};
        return !forward;
    };
    if (forward) {
        for (qint64 start = std::max<qint64>(0, offset); start <= lastStart; start += chunkSize) {
            if (isCancelled && isCancelled()) {
                return result;
            }
            result.readError =
                !searchStretch(content, pattern, start, std::min(start + chunkSize - 1, lastStart) + length, keep);
            if (result.readError || !result.matches.empty()) {
                return result;
            }
        }
        return result;
    }
    for (qint64 end = std::min(offset - 1, lastStart); end >= 0; end -= chunkSize) {
        if (isCancelled && isCancelled()) {
            return result;
        }
        const qint64 start = std::max<qint64>(0, end - chunkSize + 1);
        result.readError = !searchStretch(content, pattern, start, end + length, keep);
        if (result.readError || !result.matches.empty()) {
            return result;
        }
    }
    return result;
}

HexSearchResult findAllHex(const HexContent& content, const HexPattern& wanted, size_t limit,
                           const HexSearchStop& isCancelled)
{
    const HexPattern pattern = folded(wanted);
    HexSearchResult result;
    const qint64 length = pattern.bytes.size();
    const qint64 lastStart = content.size() - length;
    if (length == 0) {
        return result;
    }
    for (qint64 start = 0; start <= lastStart; start += chunkSize) {
        if (isCancelled && isCancelled()) {
            return {};
        }
        const auto add = [&](qint64 match) {
            if (result.matches.empty() || match >= result.matches.back() + length) {
                result.tooMany = result.matches.size() >= limit;
                if (!result.tooMany) {
                    result.matches.push_back(match);
                }
            }
            return !result.tooMany;
        };
        result.readError =
            !searchStretch(content, pattern, start, std::min(start + chunkSize - 1, lastStart) + length, add);
        if (result.readError || result.tooMany) {
            result.matches.clear();
            return result;
        }
    }
    return result;
}

} // namespace chrono_compare
