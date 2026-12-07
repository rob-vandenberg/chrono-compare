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

#include "settings/theme.h"

#include <QObject>

// --- Version ------------------------------------------------------------
// appearance.h 0.0.19

// --- Version history ----------------------------------------------------
// v0.0.19: The language of settings, without windows
// v0.0.9: Initial release

class QSettings;

namespace chrono_compare {

// The theme, the scale and the language the program is shown in. What is
// chosen is shown at once, and kept only when it is saved.
class Appearance : public QObject
{
    Q_OBJECT

public:
    // Puts what the settings say in use, and follows the system's theme while that is chosen.
    explicit Appearance(QSettings& settings, QObject* parent = nullptr);

    Theme theme() const { return m_theme; }
    void setTheme(Theme theme);
    int scale() const;
    void setScale(int percent);
    // "en_US"
    QString language() const { return m_language; }
    void setLanguage(const QString& language);

    void save();

    struct Language
    {
        QString code{};
        QString name{}; // in the language itself
    };
    static QList<Language> languages();
    // The language these settings choose, without putting anything in use.
    static QString languageOf(const QSettings& settings);

signals:
    // The colors or the theme changed; what keeps colors of its own makes them again.
    void themeChanged();
    void scaleChanged();

private:
    void showTheme();

    QSettings& m_settings;
    Theme m_theme = Theme::System;
    QString m_language;
};

} // namespace chrono_compare
