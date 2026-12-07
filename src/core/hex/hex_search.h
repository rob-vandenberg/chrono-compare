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

#pragma once

#include "hex/hex_content.h"

#include <QString>

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// hex_search.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

enum class HexSearchKind {
    Text,        // as UTF-8
    UnicodeText, // as UTF-16, little endian
    Bytes,       // as hexadecimal digits
};

struct HexPattern
{
    QByteArray bytes{};
    bool ignoreCase = false; // of the letters A to Z
};

// Bytes written as hexadecimal digits, with or without spaces; nothing when it is something else.
std::optional<QByteArray> bytesOfHex(const QString& text);
// The bytes that are looked for; none when the text is no pattern of that kind.
std::optional<QByteArray> searchBytes(const QString& text, HexSearchKind kind);

struct HexSearchResult
{
    bool readError = false;
    bool tooMany = false;
    std::vector<qint64> matches{};
};
using HexSearchStop = std::function<bool()>;

// The first match that starts at or after the offset, or the last one that starts before it. Not for the GUI thread.
HexSearchResult findHex(const HexContent& content, const HexPattern& pattern, qint64 offset, bool forward,
                        const HexSearchStop& isCancelled = {});
// Every match, none overlapping another; tooMany when there are more than the limit.
HexSearchResult findAllHex(const HexContent& content, const HexPattern& pattern, size_t limit,
                           const HexSearchStop& isCancelled = {});

} // namespace chrono_compare
