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

#include <functional>
#include <iconv.h>

// --- Version ------------------------------------------------------------
// text_encoder.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// Turns text into bytes, piece by piece.
class TextEncoder
{
public:
    // Called for every character that cannot be written; position counts in the piece's UTF-16 units.
    using Unrepresentable = std::function<void(qsizetype position, char32_t character)>;

    // writeKeptBytes: bytes kept by the decoder are written back as they were.
    TextEncoder(const QString& encodingName, bool writeKeptBytes);
    ~TextEncoder();
    TextEncoder(const TextEncoder&) = delete;
    TextEncoder& operator=(const TextEncoder&) = delete;

    bool valid() const;
    // A character that cannot be written becomes a question mark.
    QByteArray encode(const QString& text, const Unrepresentable& unrepresentable);
    // The bytes that close the text, for encodings that have them.
    QByteArray finish();

private:
    void convert(const char16_t* units, qsizetype count, qsizetype start, QByteArray& bytes,
                 const Unrepresentable& unrepresentable);

    iconv_t m_converter;
    bool m_writeKeptBytes;
};

} // namespace chrono_compare
