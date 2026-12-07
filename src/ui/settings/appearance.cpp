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


#include "settings/appearance.h"

#include "settings/program_scale.h"
#include "settings/scaled_style.h"

#include <QApplication>
#include <QSettings>
#include <QStyleFactory>
#include <QStyleHints>

// --- Version ------------------------------------------------------------
// appearance.cpp 0.2.34

// --- Version history ----------------------------------------------------
// v0.2.34: The color of menus
// v0.0.19: The language of settings, without windows
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr QLatin1StringView themeKey("general/theme");
constexpr QLatin1StringView scaleKey("general/scale");
constexpr QLatin1StringView languageKey("general/language");
constexpr int standardScale = 100;

} // namespace

Appearance::Appearance(QSettings& settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_theme(themeFromName(settings.value(themeKey).toString()))
    , m_language(languageOf(settings))
{
    if (qobject_cast<ScaledStyle*>(QApplication::style()) == nullptr) {
        QApplication::setStyle(new ScaledStyle(QStyleFactory::create(QStringLiteral("Fusion"))));
    }
    setProgramScale(settings.value(scaleKey, standardScale).toInt());
    showTheme();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (m_theme == Theme::System) {
            showTheme();
        }
    });
}

QList<Appearance::Language> Appearance::languages()
{
    return {{.code = QStringLiteral("en_US"), .name = QStringLiteral("English (United States)")}};
}

QString Appearance::languageOf(const QSettings& settings)
{
    return settings.value(languageKey, languages().first().code).toString();
}

void Appearance::showTheme()
{
    if (auto* style = qobject_cast<ScaledStyle*>(QApplication::style())) {
        style->setMenuBackground(menuBackground(m_theme));
    }
    QApplication::setPalette(isDark(m_theme) ? darkPalette() : lightPalette());
    emit themeChanged();
}

void Appearance::setTheme(Theme theme)
{
    if (theme != m_theme) {
        m_theme = theme;
        showTheme();
    }
}

int Appearance::scale() const
{
    return programScale();
}

void Appearance::setScale(int percent)
{
    if (validProgramScale(percent) != programScale()) {
        setProgramScale(percent);
        emit scaleChanged();
    }
}

void Appearance::setLanguage(const QString& language)
{
    m_language = language;
}

void Appearance::save()
{
    m_settings.setValue(themeKey, themeName(m_theme));
    m_settings.setValue(scaleKey, scale());
    m_settings.setValue(languageKey, m_language);
}

} // namespace chrono_compare
