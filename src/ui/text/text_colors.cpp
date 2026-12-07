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

#include "text/text_colors.h"

#include <QPalette>

// --- Version ------------------------------------------------------------
// text_colors.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The color of edited output
// v0.0.8: Initial release

namespace chrono_compare {

TextColors TextColors::light()
{
    TextColors colors;
    colors.setStyle(TextElement::DefaultText, {.text = QColor(Qt::black), .background = QColor(0xffffff)});
    colors.setStyle(TextElement::Gutter, {.text = QColor(0x707070), .background = QColor(0xf0f0f0)});
    colors.setStyle(TextElement::VisibleWhitespace, {.text = QColor(0x9a9a9a)});
    colors.setStyle(TextElement::Current, {.text = QColor(0xd0d0d0)});
    colors.setStyle(TextElement::Selection, {.textBackground = QColor(0xa8c8f0)});
    colors.setStyle(TextElement::ImportantDifference, {.text = QColor(0xf00000), .background = QColor(0xffe6e6)});
    colors.setStyle(TextElement::UnimportantDifference, {.text = QColor(0x0000ff), .background = QColor(0xeeeefc)});
    colors.setStyle(TextElement::Replacement, {.text = QColor(0x008080), .background = QColor(0xeeeefc)});
    colors.setStyle(TextElement::Orphan, {.text = QColor(0xf00000), .background = QColor(0xffe6e6)});
    colors.setStyle(TextElement::LeftChange, {.background = QColor(0xd5fffe)});
    colors.setStyle(TextElement::RightChange, {.background = QColor(0xf7e3fe)});
    colors.setStyle(TextElement::SameChange, {.background = QColor(0xe6e6e6)});
    colors.setStyle(TextElement::Conflict, {.text = QColor(0xf00000), .background = QColor(0xffe6e6)});
    colors.setStyle(TextElement::EditedOutput, {.background = QColor(0xfff6c8)});
    colors.setStyle(TextElement::Gap, {.text = QColor(0xb3b3b3)});
    colors.setStyle(TextElement::EndOfFile, {.text = QColor(0xe4e4e4), .background = QColor(0xffffff)});
    colors.stripe = QColor(0xf6f8fa);
    colors.columnLine = QColor(0xd0d0d0);
    colors.bookmark = QColor(0x2f6fc0);
    colors.conflictBar = QColor(0xff4040);
    colors.sectionMark = QColor(0x606060);
    return colors;
}

TextColors TextColors::dark()
{
    TextColors colors;
    colors.setStyle(TextElement::DefaultText, {.text = QColor(0xd8dbe0), .background = QColor(0x1e2126)});
    colors.setStyle(TextElement::Gutter, {.text = QColor(0x8d939c), .background = QColor(0x2a2e34)});
    colors.setStyle(TextElement::VisibleWhitespace, {.text = QColor(0x6c727b)});
    colors.setStyle(TextElement::Current, {.text = QColor(0x4d535c)});
    colors.setStyle(TextElement::Selection, {.textBackground = QColor(0x2f5688)});
    colors.setStyle(TextElement::ImportantDifference, {.text = QColor(0xff8080), .background = QColor(0x47282c)});
    colors.setStyle(TextElement::UnimportantDifference, {.text = QColor(0x8ab4ff), .background = QColor(0x272f48)});
    colors.setStyle(TextElement::Replacement, {.text = QColor(0x5fd0d0), .background = QColor(0x272f48)});
    colors.setStyle(TextElement::Orphan, {.text = QColor(0xff8080), .background = QColor(0x47282c)});
    colors.setStyle(TextElement::LeftChange, {.background = QColor(0x15454a)});
    colors.setStyle(TextElement::RightChange, {.background = QColor(0x432a52)});
    colors.setStyle(TextElement::SameChange, {.background = QColor(0x383d44)});
    colors.setStyle(TextElement::Conflict, {.text = QColor(0xff8080), .background = QColor(0x47282c)});
    colors.setStyle(TextElement::EditedOutput, {.background = QColor(0x4a4322)});
    colors.setStyle(TextElement::Gap, {.text = QColor(0x565c65)});
    colors.setStyle(TextElement::EndOfFile, {.text = QColor(0x30353c), .background = QColor(0x1e2126)});
    colors.stripe = QColor(0x22262c);
    colors.columnLine = QColor(0x41464e);
    colors.bookmark = QColor(0x4d8fe0);
    colors.conflictBar = QColor(0xe05050);
    colors.sectionMark = QColor(0xa0a6ae);
    return colors;
}

TextColors TextColors::forPalette(const QPalette& palette)
{
    const bool isDark = palette.color(QPalette::Base).lightness() < palette.color(QPalette::Text).lightness();
    return isDark ? dark() : light();
}

} // namespace chrono_compare
