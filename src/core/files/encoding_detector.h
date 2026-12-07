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

#include "files/text_encoding.h"

// --- Version ------------------------------------------------------------
// encoding_detector.h 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

// Finds out how a text is stored. It is fed the whole file, piece by piece:
// one wrong byte at the very end can still show that it is not UTF-8.
class EncodingDetector
{
public:
    struct Result
    {
        TextEncoding encoding;
        bool looksBinary = false;
    };

    void feed(const QByteArray& bytes);
    // fallbackEncoding: for a text without a mark that is not UTF-8.
    Result result(const QString& fallbackEncoding) const;

private:
    void followUtf8(unsigned char byte);

    QByteArray m_sample; // the beginning of the file
    int m_continuationsLeft = 0;
    unsigned char m_lowestNext = 0x80;
    unsigned char m_highestNext = 0xBF;
    qint64 m_goodSequences = 0;
    qint64 m_badSequences = 0;
};

} // namespace chrono_compare
