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

#include "mediacompare/media_colors.h"

#include "text/text_colors.h"

#include <QCoreApplication>
#include <QPalette>
#include <QSettings>

// --- Version ------------------------------------------------------------
// media_colors.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

bool isDark(const QPalette& palette)
{
    return palette.color(QPalette::Base).lightness() < palette.color(QPalette::Text).lightness();
}

QString keyOf(const QPalette& palette, const char* name)
{
    return QStringLiteral("media-colors/%1/%2")
        .arg(isDark(palette) ? QLatin1String("dark") : QLatin1String("light"), QLatin1String(name));
}

MediaColors lightColors()
{
    return {.text = QColor(Qt::black),
            .background = QColor(0xffffff),
            .importantText = QColor(0xf00000),
            .importantBackground = QColor(0xffe6e6),
            .unimportantText = QColor(0x0000ff),
            .unimportantBackground = QColor(0xe9eefc),
            .orphanText = QColor(0xf00000),
            .orphanBackground = QColor(0xf0e2fe),
            .selection = QColor(0xa8c8f0),
            .whitespace = QColor(0x9a9a9a),
            .gap = QColor(0xb3b3b3)};
}

MediaColors darkColors()
{
    return {.text = QColor(0xd8dbe0),
            .background = QColor(0x1e2126),
            .importantText = QColor(0xff8080),
            .importantBackground = QColor(0x47282c),
            .unimportantText = QColor(0x8ab4ff),
            .unimportantBackground = QColor(0x272f48),
            .orphanText = QColor(0xff8080),
            .orphanBackground = QColor(0x3d2a4c),
            .selection = QColor(0x2f5688),
            .whitespace = QColor(0x6c727b),
            .gap = QColor(0x565c65)};
}

} // namespace

const QList<MediaColorElement>& mediaColorElements()
{
    static const QList<MediaColorElement> elements{
        {"text", QT_TRANSLATE_NOOP("MediaColorsSection", "Default text"), &MediaColors::text},
        {"background", QT_TRANSLATE_NOOP("MediaColorsSection", "Default background"), &MediaColors::background},
        {"important-text", QT_TRANSLATE_NOOP("MediaColorsSection", "Important difference: text"),
         &MediaColors::importantText},
        {"important-background", QT_TRANSLATE_NOOP("MediaColorsSection", "Important difference: background"),
         &MediaColors::importantBackground},
        {"unimportant-text", QT_TRANSLATE_NOOP("MediaColorsSection", "Unimportant difference: text"),
         &MediaColors::unimportantText},
        {"unimportant-background", QT_TRANSLATE_NOOP("MediaColorsSection", "Unimportant difference: background"),
         &MediaColors::unimportantBackground},
        {"orphan-text", QT_TRANSLATE_NOOP("MediaColorsSection", "On one side only: text"), &MediaColors::orphanText},
        {"orphan-background", QT_TRANSLATE_NOOP("MediaColorsSection", "On one side only: background"),
         &MediaColors::orphanBackground},
        {"selection", QT_TRANSLATE_NOOP("MediaColorsSection", "Selection"), &MediaColors::selection},
        {"whitespace", QT_TRANSLATE_NOOP("MediaColorsSection", "Visible whitespace"), &MediaColors::whitespace},
        {"gap", QT_TRANSLATE_NOOP("MediaColorsSection", "Hatching"), &MediaColors::gap},
    };
    return elements;
}

MediaColors MediaColors::standard(const QPalette& palette)
{
    return isDark(palette) ? darkColors() : lightColors();
}

MediaColors MediaColors::load(const QSettings& settings, const QPalette& palette)
{
    MediaColors colors = standard(palette);
    for (const MediaColorElement& element : mediaColorElements()) {
        if (const QColor color(settings.value(keyOf(palette, element.name)).toString()); color.isValid()) {
            colors.*element.color = color;
        }
    }
    return colors;
}

void MediaColors::save(QSettings& settings, const QPalette& palette) const
{
    const MediaColors usual = standard(palette);
    for (const MediaColorElement& element : mediaColorElements()) {
        const QString key = keyOf(palette, element.name);
        if (this->*element.color == usual.*element.color) {
            settings.remove(key);
        } else {
            settings.setValue(key, (this->*element.color).name());
        }
    }
}

TextColors MediaColors::textColors(const QPalette& palette) const
{
    TextColors colors = TextColors::forPalette(palette);
    colors.setStyle(TextElement::DefaultText, {.text = text, .background = background});
    colors.setStyle(TextElement::VisibleWhitespace, {.text = whitespace});
    colors.setStyle(TextElement::Selection, {.textBackground = selection});
    colors.setStyle(TextElement::ImportantDifference, {.text = importantText, .background = importantBackground});
    colors.setStyle(TextElement::UnimportantDifference,
                    {.text = unimportantText, .background = unimportantBackground});
    colors.setStyle(TextElement::Orphan, {.text = orphanText, .background = orphanBackground});
    colors.setStyle(TextElement::Gap, {.text = gap});
    return colors;
}

} // namespace chrono_compare
