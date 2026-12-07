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

#include "hex/hex_comparison.h"

// --- Version ------------------------------------------------------------
// hex_comparison.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

class WindowSource : public ByteSource
{
public:
    WindowSource(const HexContent& content, qint64 start, qint64 end)
        : m_content(content)
        , m_start(start)
        , m_size(end - start)
    {
    }

    qint64 size() const override { return m_size; }
    bool read(qint64 offset, char* buffer, qint64 length) override
    {
        return m_content.read(m_start + offset, buffer, length);
    }

private:
    const HexContent& m_content;
    const qint64 m_start;
    const qint64 m_size;
};

} // namespace

ByteComparison compareHexContents(const HexContent& left, const HexContent& right, const HexWindow& window,
                                  ByteAlignment alignment, const CompareControl& control)
{
    WindowSource leftSource(left, window.leftStart, window.leftEnd);
    WindowSource rightSource(right, window.rightStart, window.rightEnd);
    return compareBytes(leftSource, rightSource, alignment, control);
}

} // namespace chrono_compare
