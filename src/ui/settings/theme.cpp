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


#include "settings/theme.h"

#include <QGuiApplication>
#include <QStyleHints>

#include <array>
#include <utility>

// --- Version ------------------------------------------------------------
// theme.cpp 0.2.35

// --- Version history ----------------------------------------------------
// v0.2.35: Menus #35383B
// v0.2.34: The color of menus
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

using Colors = std::array<std::pair<QPalette::ColorRole, QRgb>, 21>;

constexpr Colors lightColors{{
    {QPalette::Window, 0xffeef1f4},
    {QPalette::WindowText, 0xff1b1f24},
    {QPalette::Base, 0xffffffff},
    {QPalette::AlternateBase, 0xfff5f7f9},
    {QPalette::Text, 0xff1b1f24},
    {QPalette::PlaceholderText, 0xff78828c},
    {QPalette::Button, 0xffe3e8ed},
    {QPalette::ButtonText, 0xff1b1f24},
    {QPalette::BrightText, 0xffffffff},
    {QPalette::Highlight, 0xff2f72b5},
    {QPalette::HighlightedText, 0xffffffff},
    {QPalette::Link, 0xff1b5fa5},
    {QPalette::LinkVisited, 0xff6b429c},
    {QPalette::ToolTipBase, 0xfffbfbe6},
    {QPalette::ToolTipText, 0xff1b1f24},
    {QPalette::Light, 0xffffffff},
    {QPalette::Midlight, 0xfff3f5f7},
    {QPalette::Mid, 0xffb5bdc5},
    {QPalette::Dark, 0xff8e98a2},
    {QPalette::Shadow, 0xff6a737c},
    {QPalette::Accent, 0xff2f72b5},
}};

constexpr Colors darkColors{{
    {QPalette::Window, 0xff2a2e33},
    {QPalette::WindowText, 0xffe6e9ec},
    {QPalette::Base, 0xff1e2226},
    {QPalette::AlternateBase, 0xff25292e},
    {QPalette::Text, 0xffe6e9ec},
    {QPalette::PlaceholderText, 0xff89939d},
    {QPalette::Button, 0xff363b41},
    {QPalette::ButtonText, 0xffe6e9ec},
    {QPalette::BrightText, 0xffffffff},
    {QPalette::Highlight, 0xff3b7dc0},
    {QPalette::HighlightedText, 0xffffffff},
    {QPalette::Link, 0xff70aeee},
    {QPalette::LinkVisited, 0xffb294e0},
    {QPalette::ToolTipBase, 0xff3a4047},
    {QPalette::ToolTipText, 0xffe6e9ec},
    {QPalette::Light, 0xff464c53},
    {QPalette::Midlight, 0xff393e44},
    {QPalette::Mid, 0xff22262a},
    {QPalette::Dark, 0xff191c20},
    {QPalette::Shadow, 0xff121417},
    {QPalette::Accent, 0xff3b7dc0},
}};

constexpr QRgb darkMenuBackground = 0xff35383b;

QPalette makePalette(const Colors& colors, QRgb disabledText)
{
    QPalette palette;
    for (const auto& [role, color] : colors) {
        palette.setColor(role, QColor(color));
    }
    for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        palette.setColor(QPalette::Disabled, role, QColor(disabledText));
    }
    return palette;
}

} // namespace

QString themeName(Theme theme)
{
    return theme == Theme::Light ? QStringLiteral("light")
         : theme == Theme::Dark  ? QStringLiteral("dark")
                                 : QStringLiteral("system");
}

Theme themeFromName(const QString& name)
{
    return name == QLatin1String("light") ? Theme::Light
         : name == QLatin1String("dark")  ? Theme::Dark
                                          : Theme::System;
}

bool isDark(Theme theme)
{
    return theme == Theme::System ? QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark
                                  : theme == Theme::Dark;
}

QPalette lightPalette()
{
    return makePalette(lightColors, 0xff9aa2aa);
}

QPalette darkPalette()
{
    return makePalette(darkColors, 0xff737b83);
}

QColor menuBackground(Theme theme)
{
    return isDark(theme) ? QColor(darkMenuBackground) : QColor();
}

} // namespace chrono_compare
