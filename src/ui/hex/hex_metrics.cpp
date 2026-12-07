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

#include "hex/hex_metrics.h"

#include "hex/hex_values.h"
#include "settings/program_scale.h"

#include <QFontMetrics>

#include <algorithm>
#include <cmath>

// --- Version ------------------------------------------------------------
// hex_metrics.cpp 0.1.24

// --- Version history ----------------------------------------------------
// v0.1.24: Exact widths: rounded once from 100%
// v0.1.23: Every size follows the scale
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 mostBytes = 16;
constexpr qint64 stepOfBytes = 4;

} // namespace

HexMetrics::HexMetrics(const HexViewOptions& options, qint64 largestSize, qint64 rowLength)
    : m_percent(programScale())
    , m_rowLength(rowLength)
    , m_group(options.bytesPerGroup)
{
    const QFontMetrics metrics(scaledFont(options.font()));
    m_lineHeight = metrics.height() + scaledSize(1);
    m_baseline = metrics.ascent();
    m_characterAtFullSize = QFontMetrics(options.font()).horizontalAdvance(QLatin1Char('0'));
    m_addressDigits = int(hexAddress(largestSize).size());
    m_addressAtFullSize = options.showAddresses ? (m_addressDigits + 1) * m_characterAtFullSize : 0;
}

int HexMetrics::scaled(int atFullSize) const
{
    return qRound(atFullSize * m_percent / 100.0);
}

int HexMetrics::hexAtFullSize(qint64 column) const
{
    const qint64 groups = m_group > 0 ? column / m_group : 0;
    return m_addressAtFullSize + m_characterAtFullSize / 2 + int(column * 3 + groups) * m_characterAtFullSize;
}

int HexMetrics::textAtFullSize(qint64 column) const
{
    return hexAtFullSize(m_rowLength - 1) + int(5 + column) * m_characterAtFullSize;
}

int HexMetrics::characterWidth() const
{
    return std::max(1, scaled(m_characterAtFullSize));
}

int HexMetrics::addressWidth() const
{
    return scaled(m_addressAtFullSize);
}

int HexMetrics::hexX(qint64 column) const
{
    return scaled(hexAtFullSize(column));
}

int HexMetrics::hexWidth() const
{
    return scaled(2 * m_characterAtFullSize);
}

int HexMetrics::textX(qint64 column) const
{
    return scaled(textAtFullSize(column));
}

int HexMetrics::totalWidth() const
{
    return scaled(textAtFullSize(m_rowLength) + m_characterAtFullSize / 2);
}

qint64 HexMetrics::columnAt(int x, bool& inText) const
{
    inText = x >= textX(0) - characterWidth();
    if (inText) {
        return std::clamp<qint64>(qRound((x - textX(0)) / (m_characterAtFullSize * m_percent / 100.0)), 0, m_rowLength);
    }
    qint64 nearest = 0;
    for (qint64 column = 1; column <= m_rowLength; ++column) {
        if (std::abs(hexX(column) - x) < std::abs(hexX(nearest) - x)) {
            nearest = column;
        }
    }
    return nearest;
}

qint64 HexMetrics::fittingRowLength(const HexViewOptions& options, qint64 largestSize, int width)
{
    if (options.bytesPerRow > 0) {
        return options.bytesPerRow;
    }
    for (qint64 length = mostBytes; length > stepOfBytes; length -= stepOfBytes) {
        if (HexMetrics(options, largestSize, length).totalWidth() <= width) {
            return length;
        }
    }
    return stepOfBytes;
}

} // namespace chrono_compare
