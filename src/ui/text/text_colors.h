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

#include <QColor>
#include <QHash>

#include <array>

// --- Version ------------------------------------------------------------
// text_colors.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The color of edited output
// v0.0.8: Initial release

class QPalette;

namespace chrono_compare {

// What a text pane colors, in the order of the list of the settings: a lower
// one overrides a higher one.
enum class TextElement {
    DefaultText,
    Gutter,
    VisibleWhitespace,
    Current,
    Selection,
    ImportantDifference,
    UnimportantDifference,
    Replacement,
    Orphan,
    LeftChange,
    RightChange,
    SameChange,
    Conflict,
    EditedOutput, // what was typed into the output of a merge
    Gap,       // rows without a line; the text color is that of the hatching
    EndOfFile, // beyond the last line
    Count,
};

// An invalid color: what a higher element set stays.
struct TextStyle
{
    QColor text{};
    QColor background{};     // of the whole line
    QColor textBackground{}; // behind the text itself
    bool bold = false;
    bool italic = false;
};

// The colors of the file views.
class TextColors
{
public:
    static TextColors light();
    static TextColors dark();
    // The one that suits the windows' palette.
    static TextColors forPalette(const QPalette& palette);

    const TextStyle& style(TextElement element) const { return m_styles[size_t(element)]; }
    void setStyle(TextElement element, const TextStyle& style) { m_styles[size_t(element)] = style; }
    // The elements of the grammar, by the number the syntax source gives.
    TextStyle syntaxStyle(int element) const { return m_syntax.value(element); }
    void setSyntaxStyle(int element, const TextStyle& style) { m_syntax.insert(element, style); }

    QColor stripe{};
    QColor columnLine{};
    QColor bookmark{};
    QColor conflictBar{};
    QColor sectionMark{};
    bool useStripes = false;
    bool useSystemSelection = false; // selected text loses the other colors

private:
    std::array<TextStyle, size_t(TextElement::Count)> m_styles;
    QHash<int, TextStyle> m_syntax;
};

} // namespace chrono_compare
