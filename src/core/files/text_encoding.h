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

#include <QByteArray>
#include <QString>
#include <QStringList>

// --- Version ------------------------------------------------------------
// text_encoding.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// How a text is stored. The name is one that iconv knows.
struct TextEncoding
{
    QString name = QStringLiteral("UTF-8");
    bool byteOrderMark = false;

    bool operator==(const TextEncoding& other) const = default;
};

// The name this program uses for an encoding: upper case, without iconv's
// "//" suffixes, and with the byte order written out (UTF-16 becomes UTF-16LE).
QString normalizedEncodingName(const QString& name);
bool isKnownEncoding(const QString& name);
// The usual encodings this computer knows, for a list to choose from. Every
// other name that iconv knows is accepted too.
QStringList usualEncodings();
// The bytes of the encoding's byte order mark; empty when it has none.
QByteArray byteOrderMarkOf(const QString& encodingName);
// What a text without any mark is taken for when it is not UTF-8: the
// locale's encoding, and Windows-1252 where the locale itself is UTF-8.
QString systemFallbackEncoding();

// A byte the encoding could not read is kept in the text as a lone low
// surrogate, U+DC00 plus the byte, so that saving writes it back unchanged.
constexpr bool isKeptByte(char16_t unit)
{
    return unit >= 0xDC00 && unit <= 0xDCFF;
}

} // namespace chrono_compare
