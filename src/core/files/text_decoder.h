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

#include <iconv.h>

// --- Version ------------------------------------------------------------
// text_decoder.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// Turns bytes into text, piece by piece. A byte that cannot be read is kept
// (isKeptByte), so nothing is lost when the text is saved again.
class TextDecoder
{
public:
    explicit TextDecoder(const QString& encodingName);
    ~TextDecoder();
    TextDecoder(const TextDecoder&) = delete;
    TextDecoder& operator=(const TextDecoder&) = delete;

    bool valid() const;
    QString decode(const QByteArray& bytes, bool isLast);
    qint64 keptByteCount() const { return m_keptByteCount; }

private:
    iconv_t m_converter;
    QByteArray m_pending; // a character cut off at the end of a piece
    qint64 m_keptByteCount = 0;
};

} // namespace chrono_compare
