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

#include "text/text_pane_settings.h"

#include <QFontMetricsF>
#include <QHash>
#include <QStringView>

#include <array>

// --- Version ------------------------------------------------------------
// text_metrics.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// The measures of the font of a pane.
class TextMetrics
{
public:
    explicit TextMetrics(const TextPaneSettings& settings);

    const QFont& font() const { return m_font; }
    int lineHeight() const { return m_lineHeight; }
    qreal ascent() const { return m_ascent; }
    qreal spaceWidth() const { return m_spaceWidth; }
    qreal tabWidth() const { return m_tabWidth; }
    // How wide a character is by itself.
    qreal width(char32_t character) const;
    // Where the character behind one that starts at `x` starts.
    qreal advanced(qreal x, char32_t character) const;
    // Whether the line is surely not wider than this.
    bool fits(QStringView line, qreal room) const;
    // Whether every character of the line has one and the same width, so that
    // it can be drawn and measured without a layout.
    bool isGrid(QStringView line) const;

private:
    QFont m_font;
    QFontMetricsF m_measures;
    int m_lineHeight = 1;
    qreal m_ascent = 0;
    qreal m_spaceWidth = 1;
    qreal m_tabWidth = 8;
    qreal m_widest = 1; // of the first 256 characters, without control characters
    bool m_fixedPitch = false;
    std::array<qreal, 256> m_widths;
    mutable QHash<char32_t, qreal> m_otherWidths;
};

// The text as it is shown: control characters as a box.
QString shownText(const QString& line);

} // namespace chrono_compare
