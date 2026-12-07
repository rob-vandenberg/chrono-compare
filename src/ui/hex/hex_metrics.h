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

#include "hex/hex_view_options.h"

// --- Version ------------------------------------------------------------
// hex_metrics.h 0.1.24

// --- Version history ----------------------------------------------------
// v0.1.24: Exact widths: rounded once from 100%
// v0.0.11: Initial release

namespace chrono_compare {

// Where everything of a pane stands, in pixels, before it is scrolled sideways.
class HexMetrics
{
public:
    HexMetrics() = default;
    HexMetrics(const HexViewOptions& options, qint64 largestSize, qint64 rowLength);

    int lineHeight() const { return m_lineHeight; }
    int baseline() const { return m_baseline; }
    int characterWidth() const;
    int addressDigits() const { return m_addressDigits; }
    int addressWidth() const;
    int hexX(qint64 column) const;
    int hexWidth() const;
    int textX(qint64 column) const;
    int totalWidth() const;
    // The column whose left edge is nearest; inText says whether it is in the text.
    qint64 columnAt(int x, bool& inText) const;

    // How many bytes fit in a row of that many pixels.
    static qint64 fittingRowLength(const HexViewOptions& options, qint64 largestSize, int width);

private:
    // Every place is worked out at 100% and rounded once, so that the columns grow evenly.
    int scaled(int atFullSize) const;
    int hexAtFullSize(qint64 column) const;
    int textAtFullSize(qint64 column) const;

    int m_percent = 100;
    int m_lineHeight = 1;
    int m_baseline = 1;
    int m_characterAtFullSize = 1;
    int m_addressDigits = 8;
    int m_addressAtFullSize = 0;
    qint64 m_rowLength = 16;
    int m_group = 0;
};

} // namespace chrono_compare
