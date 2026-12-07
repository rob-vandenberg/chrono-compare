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

#include "text/text_view_options.h"

#include "text/syntax_elements.h"
#include "text/text_pane_settings.h"

#include <QPalette>
#include <QSettings>

// --- Version ------------------------------------------------------------
// text_view_options.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The color of edited output
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

const QString autoIndentKey = QStringLiteral("text-editing/auto-indent");
const QString backspaceKey = QStringLiteral("text-editing/backspace-unindents");
const QString findWordKey = QStringLiteral("text-editing/find-current-word");
const QString lineCountsKey = QStringLiteral("text-editing/show-filtered-line-counts");
const QString contextKey = QStringLiteral("text-editing/context-lines");
const QString firstKey = QStringLiteral("next-difference/go-to-first-when-loaded");
const QString afterCopyKey = QStringLiteral("next-difference/go-to-next-after-copy");
const QString folderKey = QStringLiteral("next-difference/only-current-folder");
const QString wrapKey = QStringLiteral("next-difference/wrap-around");
const QString messageKey = QStringLiteral("next-difference/show-message");
const QString fontKey = QStringLiteral("file-views/editor-font");

// In the order of TextElement.
const QStringList elementNames{QStringLiteral("default-text"),
                               QStringLiteral("gutter"),
                               QStringLiteral("visible-whitespace"),
                               QStringLiteral("current"),
                               QStringLiteral("selection"),
                               QStringLiteral("important-difference"),
                               QStringLiteral("unimportant-difference"),
                               QStringLiteral("replacement"),
                               QStringLiteral("orphan"),
                               QStringLiteral("left-change"),
                               QStringLiteral("right-change"),
                               QStringLiteral("same-change"),
                               QStringLiteral("conflict"),
                               QStringLiteral("edited-output"),
                               QStringLiteral("gap"),
                               QStringLiteral("end-of-file")};

QString groupOf(const QPalette& palette)
{
    const bool isDark = palette.color(QPalette::Base).lightness() < palette.color(QPalette::Text).lightness();
    return isDark ? QStringLiteral("file-view-colors-dark/") : QStringLiteral("file-view-colors-light/");
}

QString stored(const TextStyle& style)
{
    const auto name = [](const QColor& color) { return color.isValid() ? color.name() : QStringLiteral("-"); };
    QString text = name(style.text) + QLatin1Char(' ') + name(style.background) + QLatin1Char(' ')
        + name(style.textBackground);
    if (style.bold) {
        text += QStringLiteral(" bold");
    }
    if (style.italic) {
        text += QStringLiteral(" italic");
    }
    return text;
}

TextStyle styleFrom(const QString& text, const TextStyle& standard)
{
    const QStringList parts = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.size() < 3) {
        return standard;
    }
    const auto color = [](const QString& name) { return name == QLatin1String("-") ? QColor() : QColor(name); };
    return {color(parts.at(0)), color(parts.at(1)), color(parts.at(2)), parts.contains(QLatin1String("bold")),
            parts.contains(QLatin1String("italic"))};
}

TextColors standardColors(const QPalette& palette)
{
    TextColors colors = TextColors::forPalette(palette);
    addSyntaxColors(colors, palette);
    return colors;
}

// Keeps a value only when it is not the standard one.
void keep(QSettings& settings, const QString& key, const QString& value, const QString& standard)
{
    if (value == standard) {
        settings.remove(key);
    } else {
        settings.setValue(key, value);
    }
}

} // namespace

TextEditingOptions TextEditingOptions::load(const QSettings& settings)
{
    TextEditingOptions options;
    options.autoIndent = settings.value(autoIndentKey, options.autoIndent).toBool();
    options.backspaceUnindents = settings.value(backspaceKey, options.backspaceUnindents).toBool();
    options.findCurrentWord = settings.value(findWordKey, options.findCurrentWord).toBool();
    options.showFilteredLineCounts = settings.value(lineCountsKey, options.showFilteredLineCounts).toBool();
    options.contextLines = std::clamp(settings.value(contextKey, options.contextLines).toInt(), 0, 9999);
    return options;
}

void TextEditingOptions::save(QSettings& settings) const
{
    settings.setValue(autoIndentKey, autoIndent);
    settings.setValue(backspaceKey, backspaceUnindents);
    settings.setValue(findWordKey, findCurrentWord);
    settings.setValue(lineCountsKey, showFilteredLineCounts);
    settings.setValue(contextKey, contextLines);
}

NextDifferenceOptions NextDifferenceOptions::load(const QSettings& settings)
{
    NextDifferenceOptions options;
    options.goToFirstWhenLoaded = settings.value(firstKey, options.goToFirstWhenLoaded).toBool();
    options.goToNextAfterCopy = settings.value(afterCopyKey, options.goToNextAfterCopy).toBool();
    options.onlyCurrentFolder = settings.value(folderKey, options.onlyCurrentFolder).toBool();
    options.wrapAround = settings.value(wrapKey, options.wrapAround).toBool();
    options.showMessage = settings.value(messageKey, options.showMessage).toBool();
    return options;
}

void NextDifferenceOptions::save(QSettings& settings) const
{
    settings.setValue(firstKey, goToFirstWhenLoaded);
    settings.setValue(afterCopyKey, goToNextAfterCopy);
    settings.setValue(folderKey, onlyCurrentFolder);
    settings.setValue(wrapKey, wrapAround);
    settings.setValue(messageKey, showMessage);
}

TextColors loadTextColors(const QSettings& settings, const QPalette& palette)
{
    TextColors colors = standardColors(palette);
    const QString group = groupOf(palette);
    for (int i = 0; i < int(TextElement::Count); ++i) {
        const auto element = static_cast<TextElement>(i);
        colors.setStyle(element, styleFrom(settings.value(group + elementNames.at(i)).toString(), colors.style(element)));
    }
    const QStringList names = syntaxElementNames();
    for (const QString& name : names) {
        const int number = syntaxElementNumber(name);
        const QString key = group + QStringLiteral("syntax-") + name;
        colors.setSyntaxStyle(number, styleFrom(settings.value(key).toString(), colors.syntaxStyle(number)));
    }
    colors.useStripes = settings.value(group + QStringLiteral("use-stripes"), colors.useStripes).toBool();
    colors.useSystemSelection
        = settings.value(group + QStringLiteral("use-system-selection"), colors.useSystemSelection).toBool();
    return colors;
}

void saveTextColors(QSettings& settings, const QPalette& palette, const TextColors& colors)
{
    const TextColors standard = standardColors(palette);
    const QString group = groupOf(palette);
    for (int i = 0; i < int(TextElement::Count); ++i) {
        const auto element = static_cast<TextElement>(i);
        keep(settings, group + elementNames.at(i), stored(colors.style(element)), stored(standard.style(element)));
    }
    const QStringList names = syntaxElementNames();
    for (const QString& name : names) {
        const int number = syntaxElementNumber(name);
        keep(settings, group + QStringLiteral("syntax-") + name, stored(colors.syntaxStyle(number)),
             stored(standard.syntaxStyle(number)));
    }
    settings.setValue(group + QStringLiteral("use-stripes"), colors.useStripes);
    settings.setValue(group + QStringLiteral("use-system-selection"), colors.useSystemSelection);
}

QFont loadEditorFont(const QSettings& settings)
{
    QFont font = TextPaneSettings::defaultFont();
    const QStringList parts = settings.value(fontKey).toStringList();
    if (parts.size() == 4 && parts.at(1).toDouble() > 0) {
        font.setFamily(parts.at(0));
        font.setPointSizeF(parts.at(1).toDouble());
        font.setBold(parts.at(2) == QLatin1String("bold"));
        font.setItalic(parts.at(3) == QLatin1String("italic"));
    }
    return font;
}

void saveEditorFont(QSettings& settings, const QFont& font)
{
    if (font == TextPaneSettings::defaultFont()) {
        settings.remove(fontKey);
        return;
    }
    settings.setValue(fontKey, QStringList{font.family(), QString::number(font.pointSizeF()),
                                           font.bold() ? QStringLiteral("bold") : QStringLiteral("normal"),
                                           font.italic() ? QStringLiteral("italic") : QStringLiteral("normal")});
}

TextViewOptionsNotifier& TextViewOptionsNotifier::instance()
{
    static TextViewOptionsNotifier notifier;
    return notifier;
}

} // namespace chrono_compare
