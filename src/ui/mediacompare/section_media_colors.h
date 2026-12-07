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

#include "mediacompare/media_colors.h"
#include "settings/settings_section.h"

class QListWidget;
class QPushButton;

// --- Version ------------------------------------------------------------
// section_media_colors.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

// The colors of a Media Compare, those of the theme that is shown, and the listing font.
class MediaColorsSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit MediaColorsSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;

protected:
    void changeEvent(QEvent* event) override;

private:
    void showElements();
    void showCurrent();
    void chooseColor();

    WindowManager& m_windows;
    MediaColors m_colors;
    QFont m_font;
    QListWidget* m_elements;
    QPushButton* m_color;
    QPushButton* m_standard;
};

} // namespace chrono_compare
