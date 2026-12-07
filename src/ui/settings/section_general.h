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

#include "settings/settings_section.h"
#include "settings/theme.h"

// --- Version ------------------------------------------------------------
// section_general.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Check for updates: Daily, Weekly, Monthly, Never
// v0.0.9: Initial release

class QComboBox;
class QSettings;
class QRadioButton;
class QSlider;

namespace chrono_compare {

class GeneralSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit GeneralSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;
    void revert() override;

private:
    void showTheme(Theme theme);
    void showScale();

    Appearance& m_appearance;
    QSettings& m_settings;
    QComboBox* m_language;
    QRadioButton* m_light;
    QRadioButton* m_dark;
    QRadioButton* m_system;
    QSlider* m_scale;
    QComboBox* m_updates;
    QLabel* m_scaleText;
    Theme m_themeBefore = Theme::System;
    int m_scaleBefore = 100;
};

} // namespace chrono_compare
