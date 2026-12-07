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

#include "text/syntax_elements.h"

#include "formats/file_format_library.h"

#include <QHash>
#include <QPalette>
#include <QSet>

// --- Version ------------------------------------------------------------
// syntax_elements.cpp 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

struct Numbers
{
    QHash<QString, int> byName;
    QStringList names;
};

Numbers& numbers()
{
    static Numbers all;
    return all;
}

struct StandardStyle
{
    QStringList elements;
    QRgb light;
    QRgb dark;
    bool bold = false;
    bool italic = false;
};

const QList<StandardStyle>& standardStyles()
{
    static const auto names = [](const char* list) { return QString::fromLatin1(list).split(QLatin1Char('|')); };
    static const QList<StandardStyle> styles{
        {names("Comment|Quote"), 0x2e7d32, 0x7fb785},
        {names("String|Quoted Identifier|Entity|Symbol|Regular Expression"), 0x7a3e9d, 0xc8a2e0},
        {names("Number|Sequence Number"), 0x0b6e83, 0x79c7d9},
        {names("Keyword|Type|Strong|Heading"), 0x1b4f9c, 0x8ab8f0, true},
        {names("Compiler Directive|Processing Instruction|Script|Section|Program Identification"), 0x8a5a00, 0xd9b36a},
        {names("Tag|Selector|Label|Target|Key"), 0x8c2f39, 0xe0979d},
        {names("Attribute|Property|Variable|Link"), 0x146b54, 0x84cdb6},
        {names("Emphasis"), 0x202020, 0xd8dbe0, false, true},
        {names("Code"), 0x5a4a2a, 0xcfc09a},
    };
    return styles;
}

} // namespace

int syntaxElementNumber(const QString& name)
{
    Numbers& all = numbers();
    const auto known = all.byName.constFind(name);
    if (known != all.byName.constEnd()) {
        return *known;
    }
    all.names.append(name);
    all.byName.insert(name, int(all.names.size()) - 1);
    return int(all.names.size()) - 1;
}

QString syntaxElementName(int number)
{
    return numbers().names.value(number);
}

QStringList syntaxElementNames()
{
    QSet<QString> found;
    for (const FileFormat& format : FileFormatLibrary::instance().formats()) {
        for (const GrammarItem& item : format.text.grammar) {
            found.insert(item.element);
        }
    }
    QStringList names(found.begin(), found.end());
    names.sort(Qt::CaseInsensitive);
    return names;
}

void addSyntaxColors(TextColors& colors, const QPalette& palette)
{
    const bool isDark = palette.color(QPalette::Base).lightness() < palette.color(QPalette::Text).lightness();
    for (const StandardStyle& style : standardStyles()) {
        for (const QString& element : style.elements) {
            colors.setSyntaxStyle(syntaxElementNumber(element), {.text = QColor(isDark ? style.dark : style.light),
                                                                 .background = {},
                                                                 .textBackground = {},
                                                                 .bold = style.bold,
                                                                 .italic = style.italic});
        }
    }
}

} // namespace chrono_compare
