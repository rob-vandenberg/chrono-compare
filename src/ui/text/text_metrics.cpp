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

#include "text/text_metrics.h"

#include "settings/program_scale.h"

#include <QtMath>

#include <algorithm>

// --- Version ------------------------------------------------------------
// text_metrics.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

bool isControl(char32_t character)
{
    return character < 0x20 || (character >= 0x7f && character < 0xa0);
}

} // namespace

QFont TextPaneSettings::defaultFont()
{
    QFont font(QStringLiteral("Noto Sans Mono"), 10);
    font.setStyleHint(QFont::Monospace);
    return font;
}

TextMetrics::TextMetrics(const TextPaneSettings& settings)
    : m_font(scaledFont(settings.font))
    , m_measures(m_font)
{
    m_font.setKerning(false);
    m_measures = QFontMetricsF(m_font);
    m_lineHeight = std::max(1, qCeil(m_measures.height()) + scaledSize(settings.extraLineSpacing));
    m_ascent = m_measures.ascent() + scaledSize(settings.extraLineSpacing) / 2;
    m_spaceWidth = std::max(1.0, m_measures.horizontalAdvance(QLatin1Char(' ')));
    m_tabWidth = m_spaceWidth * std::max(1, settings.tabStop);
    m_fixedPitch = true;
    for (char32_t character = 0; character < m_widths.size(); ++character) {
        const QString shown = shownText(QString(QChar(char16_t(character))));
        m_widths[character] = m_measures.horizontalAdvance(shown);
        if (!isControl(character)) {
            m_widest = std::max(m_widest, m_widths[character]);
        }
        const bool sameWidth = qAbs(m_widths[character] - m_spaceWidth) < 0.01;
        if (character >= 0x20 && character < 0x7f && !sameWidth) {
            m_fixedPitch = false;
        }
    }
}

qreal TextMetrics::width(char32_t character) const
{
    if (character < m_widths.size()) {
        return m_widths[character];
    }
    const auto known = m_otherWidths.constFind(character);
    if (known != m_otherWidths.constEnd()) {
        return *known;
    }
    const qreal width = m_measures.horizontalAdvance(QString::fromUcs4(&character, 1));
    m_otherWidths.insert(character, width);
    return width;
}

qreal TextMetrics::advanced(qreal x, char32_t character) const
{
    if (character == U'\t') {
        return (qFloor(x / m_tabWidth + 0.001) + 1) * m_tabWidth;
    }
    return x + width(character);
}

bool TextMetrics::fits(QStringView line, qreal room) const
{
    return qreal(line.size()) * m_widest <= room && std::all_of(line.begin(), line.end(), [](QChar character) {
               return character.unicode() <= 0xff && !isControl(character.unicode());
           });
}

bool TextMetrics::isGrid(QStringView line) const
{
    if (!m_fixedPitch) {
        return false;
    }
    for (const QChar character : line) {
        const char16_t unit = character.unicode();
        const bool plain = (unit >= 0x20 && unit < 0x7f) || unit == u'\t';
        if (!plain && (unit > 0xff || unit == 0xad || qAbs(m_widths[unit] - m_spaceWidth) >= 0.01)) {
            return false;
        }
    }
    return true;
}

QString shownText(const QString& line)
{
    QString shown = line;
    for (qsizetype i = 0; i < shown.size(); ++i) {
        const char16_t unit = shown.at(i).unicode();
        if ((isControl(unit) && unit != u'\t') || unit == 0x2028 || unit == 0x2029) {
            shown[i] = QChar(0x25a1);
        }
    }
    return shown;
}

} // namespace chrono_compare
